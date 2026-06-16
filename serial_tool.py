import sys
import math
import time
import collections
import serial
import serial.tools.list_ports
from PyQt5.QtWidgets import (
    QApplication, QMainWindow, QWidget, QVBoxLayout, QHBoxLayout,
    QGroupBox, QLabel, QComboBox, QPushButton, QTextEdit, QCheckBox,
    QStatusBar, QMessageBox, QGridLayout, QSplitter, QSlider,
    QRadioButton, QButtonGroup, QDoubleSpinBox, QTabWidget
)
from PyQt5.QtCore import QThread, pyqtSignal, QTimer, Qt, QRectF, QPointF
from PyQt5.QtGui import (
    QFont, QPainter, QColor, QPen, QBrush, QRadialGradient,
    QPainterPath
)

PI = math.pi


# ═══════════════════════════════════════════════════════════════════
#  Joystick Widget
# ═══════════════════════════════════════════════════════════════════
class JoystickWidget(QWidget):
    """Virtual joystick, emits x, y in range [-1000, 1000]."""
    value_changed = pyqtSignal(int, int)

    def __init__(self, parent=None):
        super().__init__(parent)
        self.setMinimumSize(260, 260)
        self._x = 0
        self._y = 0
        self._pressed = False
        self._base_r = 110
        self._knob_r = 28
        self.setMouseTracking(True)
        self.setFocusPolicy(Qt.StrongFocus)

    def resizeEvent(self, event):
        w, h = self.width(), self.height()
        self._base_r = int(min(w, h) * 0.40)
        self._knob_r = int(min(w, h) * 0.11)
        super().resizeEvent(event)

    def paintEvent(self, event):
        p = QPainter(self)
        p.setRenderHint(QPainter.Antialiasing)
        w, h = self.width(), self.height()
        cx, cy = w / 2, h / 2
        r = self._base_r

        # outer ring
        grad = QRadialGradient(cx, cy, r * 1.05)
        grad.setColorAt(0.0, QColor(55, 55, 60))
        grad.setColorAt(0.85, QColor(32, 32, 36))
        grad.setColorAt(1.0, QColor(22, 22, 26))
        p.setPen(QPen(QColor(75, 75, 85), 3))
        p.setBrush(QBrush(grad))
        p.drawEllipse(QPointF(cx, cy), r, r)

        # cross hairs
        p.setPen(QPen(QColor(65, 65, 75), 1, Qt.DashLine))
        p.drawLine(int(cx - r + 8), int(cy), int(cx + r - 8), int(cy))
        p.drawLine(int(cx), int(cy - r + 8), int(cx), int(cy + r - 8))

        # inner rings
        p.setPen(QPen(QColor(48, 48, 55), 1))
        for frac in (0.5, 0.75):
            rr = int(r * frac)
            p.drawEllipse(QPointF(cx, cy), rr, rr)

        # direction labels
        p.setPen(QColor(110, 110, 120))
        font = QFont("Microsoft YaHei", 9)
        p.setFont(font)
        p.drawText(QRectF(cx - 20, cy - r + 4, 40, 16), Qt.AlignCenter, "上")
        p.drawText(QRectF(cx - 20, cy + r - 18, 40, 16), Qt.AlignCenter, "下")
        p.drawText(QRectF(cx - r + 4, cy - 8, 40, 16), Qt.AlignCenter, "左")
        p.drawText(QRectF(cx + r - 44, cy - 8, 40, 16), Qt.AlignCenter, "右")

        # knob position
        limit = r - self._knob_r
        kx = cx + self._x / 1000.0 * limit
        ky = cy - self._y / 1000.0 * limit

        # knob
        knob_grad = QRadialGradient(kx, ky, self._knob_r)
        if self._pressed:
            knob_grad.setColorAt(0.0, QColor(0, 180, 255))
            knob_grad.setColorAt(1.0, QColor(0, 90, 160))
            border = QColor(0, 200, 255)
        else:
            knob_grad.setColorAt(0.0, QColor(0, 150, 220))
            knob_grad.setColorAt(1.0, QColor(0, 80, 140))
            border = QColor(0, 170, 240)

        p.setPen(QPen(border, 2))
        p.setBrush(QBrush(knob_grad))
        p.drawEllipse(QPointF(kx, ky), self._knob_r, self._knob_r)

        # highlight dot
        p.setPen(Qt.NoPen)
        p.setBrush(QColor(255, 255, 255, 80))
        p.drawEllipse(QPointF(kx - 5, ky - 5), 5, 5)

        p.end()

    def _map(self, pos):
        cx, cy = self.width() / 2, self.height() / 2
        dx = pos.x() - cx
        dy = pos.y() - cy
        dist = math.sqrt(dx * dx + dy * dy)
        limit = self._base_r - self._knob_r
        if limit <= 0:
            return 0, 0
        if dist > limit:
            dx *= limit / dist
            dy *= limit / dist
        return int(dx / limit * 1000), int(-dy / limit * 1000)

    def set_xy(self, x, y):
        """Programmatically set joystick position (-1000..1000)."""
        self._x = max(-1000, min(1000, int(x)))
        self._y = max(-1000, min(1000, int(y)))
        self.value_changed.emit(self._x, self._y)
        self.update()

    def get_xy(self):
        return self._x, self._y

    def mousePressEvent(self, event):
        if event.button() == Qt.LeftButton:
            self._pressed = True
            self._update_pos(event.pos())

    def mouseMoveEvent(self, event):
        if self._pressed:
            self._update_pos(event.pos())

    def mouseReleaseEvent(self, event):
        if event.button() == Qt.LeftButton:
            self._pressed = False
            self.update()

    def _update_pos(self, pos):
        self._x, self._y = self._map(pos)
        self.value_changed.emit(self._x, self._y)
        self.update()


# ═══════════════════════════════════════════════════════════════════
#  Waveform / Oscilloscope Widget
# ═══════════════════════════════════════════════════════════════════
class WaveformWidget(QWidget):
    """Real-time scrolling waveform display for motor angle telemetry."""

    def __init__(self, parent=None):
        super().__init__(parent)
        self.setMinimumSize(350, 240)
        self._t0 = time.time()
        self._maxlen = 600

        # ring buffers of (timestamp, value)
        self._act0 = collections.deque(maxlen=self._maxlen)
        self._act1 = collections.deque(maxlen=self._maxlen)
        self._tgt0 = collections.deque(maxlen=self._maxlen)
        self._tgt1 = collections.deque(maxlen=self._maxlen)

        self._window = 5.0       # visible time window (seconds), adjustable
        self._y_max = PI
        self._y_min = -PI

        self.show_m0 = True
        self.show_m1 = False
        self.show_actual = True
        self.show_target = True

        self._colors = {
            'act0':  QColor(0, 230, 130),
            'tgt0':  QColor(0, 155, 80),
            'act1':  QColor(90, 170, 255),
            'tgt1':  QColor(55, 110, 210),
            'grid':  QColor(50, 50, 62),
            'bg':    QColor(26, 26, 32),
            'border': QColor(62, 62, 72),
            'text':  QColor(155, 155, 170),
            'zero':  QColor(70, 70, 82),
        }

    def add_sample(self, act0, act1, tgt0, tgt1):
        t = time.time() - self._t0
        self._act0.append((t, act0))
        self._act1.append((t, act1))
        self._tgt0.append((t, tgt0))
        self._tgt1.append((t, tgt1))
        self.update()

    def set_window(self, seconds):
        self._window = max(1.0, min(60.0, seconds))

    def clear(self):
        self._act0.clear()
        self._act1.clear()
        self._tgt0.clear()
        self._tgt1.clear()
        self._t0 = time.time()
        self.update()

    def paintEvent(self, event):
        p = QPainter(self)
        p.setRenderHint(QPainter.Antialiasing)
        w, h = self.width(), self.height()
        m = {'l': 52, 'r': 12, 't': 8, 'b': 22}

        # background
        p.fillRect(0, 0, w, h, self._colors['bg'])
        p.setPen(QPen(self._colors['border'], 1))
        p.drawRect(0, 0, w - 1, h - 1)

        px, py = m['l'], m['t']
        pw, ph = w - m['l'] - m['r'], h - m['t'] - m['b']

        # clip to plot area
        p.setClipRect(px - 1, py - 1, pw + 2, ph + 2)

        # grid lines
        p.setPen(QPen(self._colors['grid'], 1, Qt.DotLine))
        n_gy, n_gx = 5, 6
        for i in range(n_gy + 1):
            y = py + ph * i / n_gy
            p.drawLine(px, int(y), px + pw, int(y))
        for i in range(n_gx + 1):
            x = px + pw * i / n_gx
            p.drawLine(int(x), py, int(x), py + ph)

        # zero line
        if self._y_min < 0 < self._y_max:
            zy = py + ph * (1 - (0 - self._y_min) / (self._y_max - self._y_min))
            p.setPen(QPen(self._colors['zero'], 1))
            p.drawLine(px, int(zy), px + pw, int(zy))

        # Y-axis labels
        p.setPen(self._colors['text'])
        p.setFont(QFont("Consolas", 7))
        for i in range(n_gy + 1):
            val = self._y_max - (self._y_max - self._y_min) * i / n_gy
            y = py + ph * i / n_gy
            p.drawText(QRectF(0, y - 7, m['l'] - 4, 14),
                       Qt.AlignRight | Qt.AlignVCenter, f"{val:.1f}")

        # draw traces
        if not self._act0:
            p.setClipRect(0, 0, w, h)
            p.setPen(self._colors['text'])
            p.setFont(QFont("Microsoft YaHei", 10))
            p.drawText(QRectF(px, py, pw, ph), Qt.AlignCenter, "等待数据...")
            p.end()
            return

        now = time.time() - self._t0
        t_min = now - self._window

        def draw_trace(data, color, width):
            if len(data) < 2:
                return
            # binary search for window start
            lo, hi = 0, len(data) - 1
            while lo < hi:
                mid = (lo + hi) // 2
                if data[mid][0] < t_min:
                    lo = mid + 1
                else:
                    hi = mid
            start = max(0, lo - 1)

            p.setPen(QPen(color, width))
            path = QPainterPath()
            first = True
            for i in range(start, len(data)):
                t, val = data[i]
                x = px + pw * (t - t_min) / self._window
                y = py + ph * (1 - (val - self._y_min) / (self._y_max - self._y_min))
                if first:
                    path.moveTo(x, y)
                    first = False
                else:
                    path.lineTo(x, y)
            p.drawPath(path)

        # draw order: target lines first (darker), actual on top (brighter)
        if self.show_target:
            if self.show_m0:
                draw_trace(self._tgt0, self._colors['tgt0'], 1.0)
            if self.show_m1:
                draw_trace(self._tgt1, self._colors['tgt1'], 1.0)

        if self.show_actual:
            if self.show_m0:
                draw_trace(self._act0, self._colors['act0'], 1.8)
            if self.show_m1:
                draw_trace(self._act1, self._colors['act1'], 1.8)

        # restore clip for labels
        p.setClipRect(0, 0, w, h)

        # time axis labels
        p.setPen(self._colors['text'])
        p.setFont(QFont("Consolas", 7))
        for i in range(n_gx + 1):
            t_label = t_min + self._window * i / n_gx
            x = px + pw * i / n_gx
            p.drawText(QRectF(x - 28, py + ph + 2, 56, 16),
                       Qt.AlignCenter, f"{t_label:.1f}s")

        # legend
        ly = py + 4
        items = []
        if self.show_m0:
            if self.show_actual:
                items.append(("M0 实际", self._colors['act0']))
            if self.show_target:
                items.append(("M0 目标", self._colors['tgt0']))
        if self.show_m1:
            if self.show_actual:
                items.append(("M1 实际", self._colors['act1']))
            if self.show_target:
                items.append(("M1 目标", self._colors['tgt1']))

        p.setFont(QFont("Consolas", 8))
        for label, color in items:
            p.setPen(QPen(color, 3))
            p.drawLine(px + 6, ly + 5, px + 22, ly + 5)
            p.setPen(self._colors['text'])
            p.drawText(px + 28, ly, 72, 14, Qt.AlignLeft, label)
            ly += 16

        p.end()


# ═══════════════════════════════════════════════════════════════════
#  Serial Reader Thread
# ═══════════════════════════════════════════════════════════════════
class SerialReader(QThread):
    data_received = pyqtSignal(bytes)

    def __init__(self, ser):
        super().__init__()
        self.ser = ser
        self.running = True

    def run(self):
        while self.running:
            try:
                if self.ser and self.ser.is_open and self.ser.in_waiting > 0:
                    data = self.ser.read(self.ser.in_waiting)
                    self.data_received.emit(data)
                self.msleep(10)
            except Exception:
                self.msleep(100)

    def stop(self):
        self.running = False


# ═══════════════════════════════════════════════════════════════════
#  Main Window
# ═══════════════════════════════════════════════════════════════════
class GimbalControlTool(QMainWindow):
    # Modes
    MODE_IDLE = 0
    MODE_POSITION = 1
    MODE_SPEED = 2
    MODE_HOME = 3
    MODE_CIRCLE = 4
    MODE_SINE = 5
    MODE_STABILIZE = 6

    MODE_LABELS = {
        0: "待机 (Idle)",
        1: "位置控制 (Position)",
        2: "速度控制 (Speed)",
        3: "回中 (Home)",
        4: "画圆扫描 (Circle)",
        5: "正弦波 (Sine Wave)",
        6: "稳定指向 (Stabilize)",
    }

    # motor0 = azimuth / yaw / theta, range [-PI, PI]
    # motor1 = elevation / pitch / phi,  range [-PI/2, PI/2]
    M0_MAX = PI
    M1_MAX = PI / 2.0
    M0_SPEED_MAX = 10.0   # rad/s  (at full joystick)
    M1_SPEED_MAX = 5.0    # rad/s

    # keyboard joystick step per tick (at 30 Hz → ~300 units/s)
    KEY_STEP = 10

    def __init__(self):
        super().__init__()
        self.serial_port = None
        self.reader_thread = None
        self._mode = self.MODE_IDLE
        self._joy_x = 0
        self._joy_y = 0
        self._speed_factor = 0.50
        self._integrated_m0 = 0.0
        self._integrated_m1 = 0.0
        self._telem_actual0 = 0.0
        self._telem_actual1 = 0.0
        self._telem_target0 = 0.0
        self._telem_target1 = 0.0
        self._telem_buf = b""
        self._tx_count = 0
        self._rx_count = 0
        self._connected = False

        # keyboard state tracking
        self._keys_pressed = set()

        self.init_ui()
        self.refresh_ports()
        self._start_timers()

    # ── UI Construction ──────────────────────────────────────────
    def init_ui(self):
        self.setWindowTitle("无刷电机云台控制")
        self.setMinimumSize(1020, 700)

        central = QWidget()
        self.setCentralWidget(central)
        root = QVBoxLayout(central)
        root.setSpacing(6)
        root.setContentsMargins(8, 8, 8, 8)

        # ── Serial settings bar ──
        settings = QGroupBox("串口设置")
        slayout = QGridLayout(settings)
        slayout.setSpacing(6)

        slayout.addWidget(QLabel("串口号:"), 0, 0)
        self.cb_port = QComboBox()
        self.cb_port.setMinimumWidth(140)
        slayout.addWidget(self.cb_port, 0, 1)
        btn_refresh = QPushButton("刷新")
        btn_refresh.clicked.connect(self.refresh_ports)
        slayout.addWidget(btn_refresh, 0, 2)

        slayout.addWidget(QLabel("波特率:"), 0, 3)
        self.cb_baud = QComboBox()
        self.cb_baud.addItems(["9600", "19200", "38400", "57600", "115200",
                               "230400", "460800", "921600"])
        self.cb_baud.setCurrentText("115200")
        slayout.addWidget(self.cb_baud, 0, 4)

        self.btn_open = QPushButton("打开串口")
        self.btn_open.setStyleSheet(
            "QPushButton { background-color: #4CAF50; color: white; font-weight: bold; "
            "padding: 6px 22px; border-radius: 4px; }"
            "QPushButton:hover { background-color: #45a049; }"
        )
        self.btn_open.clicked.connect(self.toggle_port)
        slayout.addWidget(self.btn_open, 0, 5)

        slayout.addWidget(QLabel(
            "协议: 角度(rad),C,P,S,W,G,K | 回传: roll,pitch,yaw"
        ), 1, 0, 1, 6)
        root.addWidget(settings)

        # ── Body: joystick | tab widget (controls + waveform) ──
        body = QSplitter(Qt.Horizontal)

        # -- Joystick panel --
        joy_panel = QWidget()
        joy_layout = QVBoxLayout(joy_panel)
        joy_layout.setContentsMargins(0, 0, 0, 0)

        jtitle = QLabel("摇杆控制  (键盘: WASD / 方向键)")
        jtitle.setFont(QFont("Microsoft YaHei", 10, QFont.Bold))
        jtitle.setAlignment(Qt.AlignCenter)
        joy_layout.addWidget(jtitle)

        self.joystick = JoystickWidget()
        self.joystick.value_changed.connect(self.on_joystick)
        joy_layout.addWidget(self.joystick, 1)

        self.lbl_joy_raw = QLabel("X:    0    Y:    0")
        self.lbl_joy_raw.setAlignment(Qt.AlignCenter)
        self.lbl_joy_raw.setFont(QFont("Consolas", 10))
        joy_layout.addWidget(self.lbl_joy_raw)

        # keyboard hint
        hint = QLabel("←↑↓→ / WASD 移动  |  空格 回中")
        hint.setAlignment(Qt.AlignCenter)
        hint.setStyleSheet("color: #777; font-size: 9px;")
        joy_layout.addWidget(hint)

        body.addWidget(joy_panel)

        # -- Right side: Tab widget --
        self.tab_widget = QTabWidget()

        # Tab 1: Controls
        ctrl_tab = QWidget()
        ctrl_layout = QVBoxLayout(ctrl_tab)
        ctrl_layout.setSpacing(8)

        # Mode
        mode_group = QGroupBox("控制模式")
        mode_layout = QVBoxLayout(mode_group)
        self.mode_btns = QButtonGroup(self)

        self.rb_idle = QRadioButton("待机 (Idle) — 停止运动")
        self.rb_position = QRadioButton("位置控制 (Position) — 摇杆=目标角度")
        self.rb_speed = QRadioButton("速度控制 (Speed) — 摇杆=旋转速度")
        self.rb_home = QRadioButton("回中 (Home) — 返回零位")
        self.rb_circle = QRadioButton("画圆扫描 (Circle) — 正弦扫描")
        self.rb_sine = QRadioButton("正弦波 (Sine Wave) — 独立正弦波")

        self.rb_stab = QRadioButton("稳定指向 (Stabilize) — 锁定方向自动补偿")

        self.rb_idle.setChecked(True)
        for rb, mode_id in [(self.rb_idle, self.MODE_IDLE),
                            (self.rb_position, self.MODE_POSITION),
                            (self.rb_speed, self.MODE_SPEED),
                            (self.rb_home, self.MODE_HOME),
                            (self.rb_circle, self.MODE_CIRCLE),
                            (self.rb_sine, self.MODE_SINE),
                            (self.rb_stab, self.MODE_STABILIZE)]:
            rb.mode_id = mode_id
            mode_layout.addWidget(rb)
            self.mode_btns.addButton(rb)

        self.mode_btns.buttonClicked.connect(self.on_mode_changed)
        ctrl_layout.addWidget(mode_group)

        # Circle parameters
        circle_group = QGroupBox("画圆参数 (正弦扫描)")
        circle_layout = QGridLayout(circle_group)
        circle_layout.addWidget(QLabel("θ 幅度 (rad):"), 0, 0)
        self.spin_amp0 = QDoubleSpinBox()
        self.spin_amp0.setRange(0.0, 20.0)
        self.spin_amp0.setValue(0.5)
        self.spin_amp0.setSingleStep(0.1)
        self.spin_amp0.setDecimals(2)
        circle_layout.addWidget(self.spin_amp0, 0, 1)

        circle_layout.addWidget(QLabel("φ 幅度 (rad):"), 1, 0)
        self.spin_amp1 = QDoubleSpinBox()
        self.spin_amp1.setRange(0.0, 20.0)
        self.spin_amp1.setValue(0.5)
        self.spin_amp1.setSingleStep(0.1)
        self.spin_amp1.setDecimals(2)
        circle_layout.addWidget(self.spin_amp1, 1, 1)

        circle_layout.addWidget(QLabel("频率 (Hz):"), 2, 0)
        self.spin_freq = QDoubleSpinBox()
        self.spin_freq.setRange(0.1, 20.0)
        self.spin_freq.setValue(1.0)
        self.spin_freq.setSingleStep(0.1)
        self.spin_freq.setDecimals(2)
        circle_layout.addWidget(self.spin_freq, 2, 1)

        btn_apply_circle = QPushButton("应用画圆参数")
        btn_apply_circle.clicked.connect(self.on_apply_circle_params)
        circle_layout.addWidget(btn_apply_circle, 3, 0, 1, 2)

        ctrl_layout.addWidget(circle_group)

        # Sine wave parameters
        sine_group = QGroupBox("正弦波参数")
        sine_layout = QGridLayout(sine_group)

        sine_layout.addWidget(QLabel("M0 振幅 (rad):"), 0, 0)
        self.spin_sine_amp0 = QDoubleSpinBox()
        self.spin_sine_amp0.setRange(0.0, 10.0)
        self.spin_sine_amp0.setValue(0.3)
        self.spin_sine_amp0.setSingleStep(0.05)
        self.spin_sine_amp0.setDecimals(3)
        sine_layout.addWidget(self.spin_sine_amp0, 0, 1)

        sine_layout.addWidget(QLabel("M1 振幅 (rad):"), 0, 2)
        self.spin_sine_amp1 = QDoubleSpinBox()
        self.spin_sine_amp1.setRange(0.0, 10.0)
        self.spin_sine_amp1.setValue(0.3)
        self.spin_sine_amp1.setSingleStep(0.05)
        self.spin_sine_amp1.setDecimals(3)
        sine_layout.addWidget(self.spin_sine_amp1, 0, 3)

        sine_layout.addWidget(QLabel("M0 频率 (Hz):"), 1, 0)
        self.spin_sine_freq0 = QDoubleSpinBox()
        self.spin_sine_freq0.setRange(0.1, 50.0)
        self.spin_sine_freq0.setValue(1.0)
        self.spin_sine_freq0.setSingleStep(0.1)
        self.spin_sine_freq0.setDecimals(2)
        sine_layout.addWidget(self.spin_sine_freq0, 1, 1)

        sine_layout.addWidget(QLabel("M1 频率 (Hz):"), 1, 2)
        self.spin_sine_freq1 = QDoubleSpinBox()
        self.spin_sine_freq1.setRange(0.1, 50.0)
        self.spin_sine_freq1.setValue(1.0)
        self.spin_sine_freq1.setSingleStep(0.1)
        self.spin_sine_freq1.setDecimals(2)
        sine_layout.addWidget(self.spin_sine_freq1, 1, 3)

        sine_layout.addWidget(QLabel("M0 相位 (rad):"), 2, 0)
        self.spin_sine_phase0 = QDoubleSpinBox()
        self.spin_sine_phase0.setRange(-PI, PI)
        self.spin_sine_phase0.setValue(0.0)
        self.spin_sine_phase0.setSingleStep(0.1)
        self.spin_sine_phase0.setDecimals(2)
        sine_layout.addWidget(self.spin_sine_phase0, 2, 1)

        sine_layout.addWidget(QLabel("M1 相位 (rad):"), 2, 2)
        self.spin_sine_phase1 = QDoubleSpinBox()
        self.spin_sine_phase1.setRange(-PI, PI)
        self.spin_sine_phase1.setValue(0.0)
        self.spin_sine_phase1.setSingleStep(0.1)
        self.spin_sine_phase1.setDecimals(2)
        sine_layout.addWidget(self.spin_sine_phase1, 2, 3)

        sine_layout.addWidget(QLabel("M0 偏移 (rad):"), 3, 0)
        self.spin_sine_offset0 = QDoubleSpinBox()
        self.spin_sine_offset0.setRange(-PI, PI)
        self.spin_sine_offset0.setValue(0.0)
        self.spin_sine_offset0.setSingleStep(0.05)
        self.spin_sine_offset0.setDecimals(3)
        sine_layout.addWidget(self.spin_sine_offset0, 3, 1)

        sine_layout.addWidget(QLabel("M1 偏移 (rad):"), 3, 2)
        self.spin_sine_offset1 = QDoubleSpinBox()
        self.spin_sine_offset1.setRange(-PI / 2, PI / 2)
        self.spin_sine_offset1.setValue(0.0)
        self.spin_sine_offset1.setSingleStep(0.05)
        self.spin_sine_offset1.setDecimals(3)
        sine_layout.addWidget(self.spin_sine_offset1, 3, 3)

        sine_layout.addWidget(QLabel("M0 波形:"), 4, 0)
        self.cb_sine_wave0 = QComboBox()
        self.cb_sine_wave0.addItems(["关闭", "正弦波", "锯齿波"])
        self.cb_sine_wave0.setCurrentIndex(1)
        sine_layout.addWidget(self.cb_sine_wave0, 4, 1)

        sine_layout.addWidget(QLabel("M1 波形:"), 4, 2)
        self.cb_sine_wave1 = QComboBox()
        self.cb_sine_wave1.addItems(["关闭", "正弦波", "锯齿波"])
        self.cb_sine_wave1.setCurrentIndex(1)
        sine_layout.addWidget(self.cb_sine_wave1, 4, 3)

        btn_apply_sine = QPushButton("应用正弦波参数")
        btn_apply_sine.clicked.connect(self.on_apply_sine_params)
        sine_layout.addWidget(btn_apply_sine, 5, 0, 1, 4)

        ctrl_layout.addWidget(sine_group)

        # Stabilize parameters
        stab_group = QGroupBox("稳定指向参数")
        stab_layout = QGridLayout(stab_group)

        stab_layout.addWidget(QLabel("Yaw 补偿增益:"), 0, 0)
        self.spin_stab_Kyaw = QDoubleSpinBox()
        self.spin_stab_Kyaw.setRange(0.0, 10.0)
        self.spin_stab_Kyaw.setValue(1.0)
        self.spin_stab_Kyaw.setSingleStep(0.1)
        self.spin_stab_Kyaw.setDecimals(2)
        stab_layout.addWidget(self.spin_stab_Kyaw, 0, 1)

        stab_layout.addWidget(QLabel("Pitch 补偿增益:"), 0, 2)
        self.spin_stab_Kpitch = QDoubleSpinBox()
        self.spin_stab_Kpitch.setRange(0.0, 10.0)
        self.spin_stab_Kpitch.setValue(1.0)
        self.spin_stab_Kpitch.setSingleStep(0.1)
        self.spin_stab_Kpitch.setDecimals(2)
        stab_layout.addWidget(self.spin_stab_Kpitch, 0, 3)

        btn_apply_stab = QPushButton("应用稳定增益")
        btn_apply_stab.clicked.connect(self.on_apply_stab_params)
        stab_layout.addWidget(btn_apply_stab, 1, 0, 1, 4)

        ctrl_layout.addWidget(stab_group)

        # Telemetry
        telem_group = QGroupBox("实时状态")
        telem_layout = QVBoxLayout(telem_group)
        self.lbl_actual0 = QLabel("电机0 实际:  --.-- rad")
        self.lbl_actual1 = QLabel("电机1 实际:  --.-- rad")
        self.lbl_target0 = QLabel("电机0 目标:  --.-- rad")
        self.lbl_target1 = QLabel("电机1 目标:  --.-- rad")
        for lbl in (self.lbl_actual0, self.lbl_actual1, self.lbl_target0, self.lbl_target1):
            lbl.setFont(QFont("Consolas", 10))
            telem_layout.addWidget(lbl)
        ctrl_layout.addWidget(telem_group)

        # Speed factor
        speed_group = QGroupBox("速度因子")
        speed_layout = QHBoxLayout(speed_group)
        self.speed_slider = QSlider(Qt.Horizontal)
        self.speed_slider.setRange(1, 100)
        self.speed_slider.setValue(50)
        self.speed_slider.valueChanged.connect(self.on_speed_changed)
        speed_layout.addWidget(self.speed_slider)
        self.lbl_speed = QLabel("50%")
        self.lbl_speed.setMinimumWidth(40)
        speed_layout.addWidget(self.lbl_speed)
        ctrl_layout.addWidget(speed_group)

        # Action buttons
        btn_row1 = QHBoxLayout()
        btn_home = QPushButton("立刻回中")
        btn_home.setStyleSheet(
            "QPushButton { background-color: #FF9800; color: white; font-weight: bold; "
            "padding: 8px; border-radius: 4px; }"
            "QPushButton:hover { background-color: #e68900; }"
        )
        btn_home.clicked.connect(self.on_home_now)
        btn_row1.addWidget(btn_home)

        btn_stop = QPushButton("紧急停止")
        btn_stop.setStyleSheet(
            "QPushButton { background-color: #f44336; color: white; font-weight: bold; "
            "padding: 8px; border-radius: 4px; }"
            "QPushButton:hover { background-color: #da190b; }"
        )
        btn_stop.clicked.connect(self.on_stop)
        btn_row1.addWidget(btn_stop)
        ctrl_layout.addLayout(btn_row1)

        self.cb_send_enabled = QCheckBox("摇杆实时发送")
        self.cb_send_enabled.setChecked(True)
        ctrl_layout.addWidget(self.cb_send_enabled)
        ctrl_layout.addStretch()

        self.tab_widget.addTab(ctrl_tab, "控制")

        # Tab 2: Waveform
        wave_tab = QWidget()
        wave_layout = QVBoxLayout(wave_tab)
        wave_layout.setSpacing(4)

        self.waveform = WaveformWidget()
        wave_layout.addWidget(self.waveform, 1)

        # waveform controls
        wave_ctrl = QHBoxLayout()

        self.cb_wave_m0 = QCheckBox("M0 方位")
        self.cb_wave_m0.setChecked(True)
        self.cb_wave_m0.toggled.connect(lambda v: setattr(self.waveform, 'show_m0', v))
        wave_ctrl.addWidget(self.cb_wave_m0)

        self.cb_wave_m1 = QCheckBox("M1 俯仰")
        self.cb_wave_m1.toggled.connect(lambda v: setattr(self.waveform, 'show_m1', v))
        wave_ctrl.addWidget(self.cb_wave_m1)

        self.cb_wave_act = QCheckBox("实际")
        self.cb_wave_act.setChecked(True)
        self.cb_wave_act.toggled.connect(lambda v: setattr(self.waveform, 'show_actual', v))
        wave_ctrl.addWidget(self.cb_wave_act)

        self.cb_wave_tgt = QCheckBox("目标")
        self.cb_wave_tgt.setChecked(True)
        self.cb_wave_tgt.toggled.connect(lambda v: setattr(self.waveform, 'show_target', v))
        wave_ctrl.addWidget(self.cb_wave_tgt)

        wave_ctrl.addStretch()

        wave_ctrl.addWidget(QLabel("时间窗口:"))
        self.slider_wave_window = QSlider(Qt.Horizontal)
        self.slider_wave_window.setRange(1, 30)
        self.slider_wave_window.setValue(5)
        self.slider_wave_window.setMaximumWidth(100)
        self.slider_wave_window.valueChanged.connect(
            lambda v: self.waveform.set_window(float(v)))
        wave_ctrl.addWidget(self.slider_wave_window)
        self.lbl_wave_window = QLabel("5s")
        self.lbl_wave_window.setMinimumWidth(28)
        self.slider_wave_window.valueChanged.connect(
            lambda v: self.lbl_wave_window.setText(f"{v}s"))
        wave_ctrl.addWidget(self.lbl_wave_window)

        btn_wave_clear = QPushButton("清除")
        btn_wave_clear.clicked.connect(self.waveform.clear)
        wave_ctrl.addWidget(btn_wave_clear)

        wave_layout.addLayout(wave_ctrl)
        self.tab_widget.addTab(wave_tab, "波形")

        body.addWidget(self.tab_widget)
        body.setStretchFactor(0, 3)
        body.setStretchFactor(1, 2)
        root.addWidget(body, 1)

        # ── Log area ──
        log_group = QGroupBox("通信日志")
        log_layout = QVBoxLayout(log_group)

        log_bar = QHBoxLayout()
        self.cb_hex_log = QCheckBox("HEX显示")
        log_bar.addWidget(self.cb_hex_log)
        log_bar.addStretch()
        btn_clear_log = QPushButton("清空")
        btn_clear_log.clicked.connect(self._clear_log)
        log_bar.addWidget(btn_clear_log)
        log_layout.addLayout(log_bar)

        self.text_log = QTextEdit()
        self.text_log.setReadOnly(True)
        self.text_log.setFont(QFont("Consolas", 9))
        self.text_log.setMaximumHeight(120)
        log_layout.addWidget(self.text_log)
        root.addWidget(log_group)

        # ── Status bar ──
        self.status_bar = QStatusBar()
        self.setStatusBar(self.status_bar)
        self.lbl_conn = QLabel("未连接")
        self.lbl_conn.setStyleSheet("color: #f44336; font-weight: bold;")
        self.status_bar.addWidget(self.lbl_conn)
        self.status_bar.addWidget(QLabel("  |  "))
        self.lbl_mode_sb = QLabel("模式: 待机")
        self.status_bar.addWidget(self.lbl_mode_sb)
        self.status_bar.addWidget(QLabel("  |  "))
        self.lbl_tx = QLabel("TX: 0")
        self.lbl_rx = QLabel("RX: 0")
        self.status_bar.addWidget(self.lbl_tx)
        self.status_bar.addWidget(self.lbl_rx)
        self.status_bar.showMessage(
            "就绪 — 选择串口并打开  |  "
            "协议: 115200,8N1  |  键盘: WASD/方向键控制摇杆")

    # ── Timers ──────────────────────────────────────────────────
    def _start_timers(self):
        # port refresh every 2 s
        self._port_timer = QTimer()
        self._port_timer.timeout.connect(self.refresh_ports)
        self._port_timer.start(2000)

        # joystick → serial at 20 Hz
        self._joy_timer = QTimer()
        self._joy_timer.timeout.connect(self._joy_tick)
        self._joy_timer.start(50)

        # telemetry UI update at 15 Hz
        self._telem_timer = QTimer()
        self._telem_timer.timeout.connect(self._telem_tick)
        self._telem_timer.start(66)

        # keyboard joystick update at 30 Hz
        self._key_timer = QTimer()
        self._key_timer.timeout.connect(self._key_tick)
        self._key_timer.start(33)

    # ── Keyboard joystick control ───────────────────────────────
    def keyPressEvent(self, event):
        if event.isAutoRepeat():
            return
        self._keys_pressed.add(event.key())
        # space = instant home
        if event.key() in (Qt.Key_Space,):
            self.joystick.set_xy(0, 0)

    def keyReleaseEvent(self, event):
        if event.isAutoRepeat():
            return
        self._keys_pressed.discard(event.key())

    def _key_tick(self):
        """Update joystick position based on held keys (30 Hz)."""
        if not self._keys_pressed:
            return
        x, y = self.joystick.get_xy()
        step = self.KEY_STEP

        if (Qt.Key_Left in self._keys_pressed or
                Qt.Key_A in self._keys_pressed):
            x -= step
        if (Qt.Key_Right in self._keys_pressed or
                Qt.Key_D in self._keys_pressed):
            x += step
        if (Qt.Key_Up in self._keys_pressed or
                Qt.Key_W in self._keys_pressed):
            y += step
        if (Qt.Key_Down in self._keys_pressed or
                Qt.Key_S in self._keys_pressed):
            y -= step

        # snap to zero when close
        if abs(x) < step:
            x = 0
        if abs(y) < step:
            y = 0

        if (x, y) != self.joystick.get_xy():
            self.joystick.set_xy(x, y)

    # ── Serial ──────────────────────────────────────────────────
    def refresh_ports(self):
        current = self.cb_port.currentText()
        self.cb_port.clear()
        ports = serial.tools.list_ports.comports()
        for port in ports:
            self.cb_port.addItem(f"{port.device} - {port.description}")
        if self.cb_port.count() == 0:
            self.cb_port.addItem("(无可用串口)")
        elif current:
            idx = self.cb_port.findText(current)
            if idx >= 0:
                self.cb_port.setCurrentIndex(idx)

    def toggle_port(self):
        if self._connected:
            self.close_port()
        else:
            self.open_port()

    def open_port(self):
        port_text = self.cb_port.currentText()
        if not port_text or "(无可用串口)" in port_text:
            QMessageBox.warning(self, "警告", "请选择有效的串口！")
            return

        port_name = port_text.split(" ")[0]
        try:
            self.serial_port = serial.Serial(
                port=port_name,
                baudrate=int(self.cb_baud.currentText()),
                bytesize=serial.EIGHTBITS,
                stopbits=serial.STOPBITS_ONE,
                parity=serial.PARITY_NONE,
                timeout=0.1,
            )
        except Exception as e:
            QMessageBox.critical(self, "错误", f"无法打开串口:\n{e}")
            return

        self.reader_thread = SerialReader(self.serial_port)
        self.reader_thread.data_received.connect(self._on_data)
        self.reader_thread.start()

        self._connected = True
        self.btn_open.setText("关闭串口")
        self.btn_open.setStyleSheet(
            "QPushButton { background-color: #f44336; color: white; font-weight: bold; "
            "padding: 6px 22px; border-radius: 4px; }"
            "QPushButton:hover { background-color: #da190b; }"
        )
        self.cb_port.setEnabled(False)
        self.cb_baud.setEnabled(False)
        self.lbl_conn.setText(f"已连接 {port_name}")
        self.lbl_conn.setStyleSheet("color: #4CAF50; font-weight: bold;")
        self.status_bar.showMessage(
            f"已打开 {port_name} @ {self.cb_baud.currentText()}  8N1")

        self._integrated_m0 = self._telem_actual0
        self._integrated_m1 = self._telem_actual1
        self.waveform.clear()

    def close_port(self):
        self._connected = False

        if self.reader_thread:
            self.reader_thread.stop()
            self.reader_thread.wait(1000)
            self.reader_thread = None

        if self.serial_port and self.serial_port.is_open:
            self.serial_port.close()
            self.serial_port = None

        self.btn_open.setText("打开串口")
        self.btn_open.setStyleSheet(
            "QPushButton { background-color: #4CAF50; color: white; font-weight: bold; "
            "padding: 6px 22px; border-radius: 4px; }"
            "QPushButton:hover { background-color: #45a049; }"
        )
        self.cb_port.setEnabled(True)
        self.cb_baud.setEnabled(True)
        self.lbl_conn.setText("未连接")
        self.lbl_conn.setStyleSheet("color: #f44336; font-weight: bold;")
        self.status_bar.showMessage("串口已关闭")

    def _send_line(self, text):
        """Send an ASCII command line to the STM32."""
        if not self._connected or not self.serial_port or not self.serial_port.is_open:
            return
        data = (text + "\n").encode("utf-8")
        try:
            self.serial_port.write(data)
            self._tx_count += len(data)
            self.lbl_tx.setText(f"TX: {self._tx_count}")
            if self.cb_hex_log.isChecked():
                self._log_append(f"[TX] {data.hex(' ').upper()}\n")
            else:
                self._log_append(f"[TX] {text}\n")
        except Exception as e:
            self.status_bar.showMessage(f"发送失败: {e}")

    def _log_append(self, text):
        """Append to log and auto-scroll to bottom."""
        self.text_log.insertPlainText(text)
        sb = self.text_log.verticalScrollBar()
        if sb:
            sb.setValue(sb.maximum())

    def _clear_log(self):
        self.text_log.clear()

    # ── Protocol commands ───────────────────────────────────────
    def cmd_set_angles(self, m0_rad, m1_rad):
        self._send_line(f"{m0_rad:.4f},{m1_rad:.4f}")

    def cmd_circle_enable(self, enable: bool):
        self._send_line(f"C,{1 if enable else 0}")

    def cmd_circle_params(self, amp0, amp1, freq):
        self._send_line(f"P,{amp0:.3f},{amp1:.3f},{freq:.2f}")

    def cmd_sine_enable(self, enable: bool):
        self._send_line(f"S,{1 if enable else 0}")

    def cmd_sine_params(self, amp0, amp1, freq0, freq1, phase0, phase1, offset0, offset1,
                         wave0=1, wave1=1):
        self._send_line(
            f"W,{amp0:.3f},{amp1:.3f},{freq0:.2f},{freq1:.2f},"
            f"{phase0:.2f},{phase1:.2f},{offset0:.3f},{offset1:.3f},"
            f"{wave0},{wave1}"
        )

    def cmd_stab_enable(self, enable: bool, kyaw=None, kpitch=None):
        if enable and kyaw is not None and kpitch is not None:
            self._send_line(f"G,1,{kyaw:.2f},{kpitch:.2f}")
        else:
            self._send_line(f"G,{1 if enable else 0}")

    def cmd_stab_gains(self, kyaw, kpitch):
        self._send_line(f"K,{kyaw:.2f},{kpitch:.2f}")

    # ── Joystick events ────────────────────────────────────────
    def on_joystick(self, x, y):
        self._joy_x = x
        self._joy_y = y
        self.lbl_joy_raw.setText(f"X: {x:5d}    Y: {y:5d}")

        if self._mode == self.MODE_POSITION and self.cb_send_enabled.isChecked():
            m0 = x / 1000.0 * self.M0_MAX
            m1 = y / 1000.0 * self.M1_MAX
            self.cmd_set_angles(m0, m1)

    # ── Mode switching ─────────────────────────────────────────
    def on_mode_changed(self, btn):
        new_mode = btn.mode_id

        if self._mode == self.MODE_CIRCLE and new_mode != self.MODE_CIRCLE:
            self.cmd_circle_enable(False)
        if self._mode == self.MODE_SINE and new_mode != self.MODE_SINE:
            self.cmd_sine_enable(False)
        if self._mode == self.MODE_STABILIZE and new_mode != self.MODE_STABILIZE:
            self.cmd_stab_enable(False)

        self._mode = new_mode
        self.lbl_mode_sb.setText(f"模式: {self.MODE_LABELS[self._mode]}")

        if new_mode == self.MODE_IDLE:
            self.cmd_set_angles(0.0, 0.0)
        elif new_mode == self.MODE_HOME:
            self.cmd_set_angles(0.0, 0.0)
            self._integrated_m0 = 0.0
            self._integrated_m1 = 0.0
        elif new_mode == self.MODE_CIRCLE:
            self.cmd_circle_params(
                self.spin_amp0.value(),
                self.spin_amp1.value(),
                self.spin_freq.value(),
            )
            self.cmd_circle_enable(True)
        elif new_mode == self.MODE_SINE:
            self.cmd_sine_params(
                self.spin_sine_amp0.value(),
                self.spin_sine_amp1.value(),
                self.spin_sine_freq0.value(),
                self.spin_sine_freq1.value(),
                self.spin_sine_phase0.value(),
                self.spin_sine_phase1.value(),
                self.spin_sine_offset0.value(),
                self.spin_sine_offset1.value(),
                self.cb_sine_wave0.currentIndex(),
                self.cb_sine_wave1.currentIndex(),
            )
            self.cmd_sine_enable(True)
        elif new_mode == self.MODE_STABILIZE:
            self.cmd_stab_enable(True,
                self.spin_stab_Kyaw.value(),
                self.spin_stab_Kpitch.value())
        elif new_mode == self.MODE_SPEED:
            self._integrated_m0 = self._telem_target0
            self._integrated_m1 = self._telem_target1

    def on_speed_changed(self, val):
        self._speed_factor = val / 100.0
        self.lbl_speed.setText(f"{val}%")

    def on_home_now(self):
        if self._mode == self.MODE_SINE:
            self.cmd_sine_enable(False)
        elif self._mode == self.MODE_CIRCLE:
            self.cmd_circle_enable(False)
        elif self._mode == self.MODE_STABILIZE:
            self.cmd_stab_enable(False)
        self.rb_home.setChecked(True)
        self._mode = self.MODE_HOME
        self.lbl_mode_sb.setText(f"模式: {self.MODE_LABELS[self._mode]}")
        self.cmd_set_angles(0.0, 0.0)
        self._integrated_m0 = 0.0
        self._integrated_m1 = 0.0
        self.joystick.set_xy(0, 0)
        self.status_bar.showMessage("已发送回中指令", 2000)

    def on_stop(self):
        if self._mode == self.MODE_CIRCLE:
            self.cmd_circle_enable(False)
        if self._mode == self.MODE_SINE:
            self.cmd_sine_enable(False)
        if self._mode == self.MODE_STABILIZE:
            self.cmd_stab_enable(False)
        self.rb_idle.setChecked(True)
        self._mode = self.MODE_IDLE
        self.lbl_mode_sb.setText(f"模式: {self.MODE_LABELS[self._mode]}")
        self.cmd_set_angles(0.0, 0.0)
        self.joystick.set_xy(0, 0)
        self.status_bar.showMessage("已发送紧急停止", 2000)

    def on_apply_circle_params(self):
        if self._mode == self.MODE_CIRCLE:
            self.cmd_circle_params(
                self.spin_amp0.value(),
                self.spin_amp1.value(),
                self.spin_freq.value(),
            )
            self.status_bar.showMessage("画圆参数已更新", 2000)
        else:
            self.status_bar.showMessage("请先切换到画圆扫描模式", 2000)

    def on_apply_sine_params(self):
        if self._mode == self.MODE_SINE:
            self.cmd_sine_params(
                self.spin_sine_amp0.value(),
                self.spin_sine_amp1.value(),
                self.spin_sine_freq0.value(),
                self.spin_sine_freq1.value(),
                self.spin_sine_phase0.value(),
                self.spin_sine_phase1.value(),
                self.spin_sine_offset0.value(),
                self.spin_sine_offset1.value(),
                self.cb_sine_wave0.currentIndex(),
                self.cb_sine_wave1.currentIndex(),
            )
            self.status_bar.showMessage("正弦波参数已更新", 2000)
        else:
            self.status_bar.showMessage("请先切换到正弦波模式", 2000)

    def on_apply_stab_params(self):
        if self._mode == self.MODE_STABILIZE:
            self.cmd_stab_gains(
                self.spin_stab_Kyaw.value(),
                self.spin_stab_Kpitch.value(),
            )
            self.status_bar.showMessage("稳定指向增益已更新", 2000)
        else:
            self.status_bar.showMessage("请先切换到稳定指向模式", 2000)

    # ── Periodic joystick tick (20 Hz) ─────────────────────────
    def _joy_tick(self):
        if not self._connected:
            return
        if not self.cb_send_enabled.isChecked():
            return

        if self._mode == self.MODE_POSITION:
            m0 = self._joy_x / 1000.0 * self.M0_MAX
            m1 = self._joy_y / 1000.0 * self.M1_MAX
            self.cmd_set_angles(m0, m1)

        elif self._mode == self.MODE_SPEED:
            dt = 0.05
            spd_m0 = (self._joy_x / 1000.0) * self.M0_SPEED_MAX * self._speed_factor
            spd_m1 = (self._joy_y / 1000.0) * self.M1_SPEED_MAX * self._speed_factor
            self._integrated_m0 += spd_m0 * dt
            self._integrated_m1 += spd_m1 * dt
            self._integrated_m0 = max(-self.M0_MAX, min(self.M0_MAX, self._integrated_m0))
            self._integrated_m1 = max(-self.M1_MAX, min(self.M1_MAX, self._integrated_m1))
            self.cmd_set_angles(self._integrated_m0, self._integrated_m1)

    # ── Telemetry parsing ──────────────────────────────────────
    def _on_data(self, data: bytes):
        self._rx_count += len(data)
        self.lbl_rx.setText(f"RX: {self._rx_count}")

        if self.cb_hex_log.isChecked():
            self._log_append(f"[RX] {data.hex(' ').upper()}\n")
            return

        self._telem_buf += data

        while True:
            idx = -1
            sep_len = 0
            for sep in (b"\r\n", b"\n"):
                pos = self._telem_buf.find(sep)
                if pos >= 0:
                    idx = pos
                    sep_len = len(sep)
                    break
            if idx < 0:
                if len(self._telem_buf) > 4096:
                    self._telem_buf = self._telem_buf[-2048:]
                break

            line = self._telem_buf[:idx].decode("utf-8", errors="replace").strip()
            self._telem_buf = self._telem_buf[idx + sep_len:]

            if not line:
                continue

            parts = line.split(",")
            if len(parts) == 4:
                try:
                    self._telem_actual0 = float(parts[0])
                    self._telem_actual1 = float(parts[1])
                    self._telem_target0 = float(parts[2])
                    self._telem_target1 = float(parts[3])
                    # feed waveform
                    self.waveform.add_sample(
                        self._telem_actual0, self._telem_actual1,
                        self._telem_target0, self._telem_target1)
                except ValueError:
                    self._log_append(f"[RX] {line}\n")
            else:
                self._log_append(f"[RX] {line}\n")

    def _telem_tick(self):
        """Update telemetry labels at ~15 Hz."""
        if not self._connected:
            return
        self.lbl_actual0.setText(
            f"电机0 实际: {self._telem_actual0:7.2f} rad  "
            f"({math.degrees(self._telem_actual0):6.1f}°)")
        self.lbl_actual1.setText(
            f"电机1 实际: {self._telem_actual1:7.2f} rad  "
            f"({math.degrees(self._telem_actual1):6.1f}°)")
        self.lbl_target0.setText(
            f"电机0 目标: {self._telem_target0:7.2f} rad  "
            f"({math.degrees(self._telem_target0):6.1f}°)")
        self.lbl_target1.setText(
            f"电机1 目标: {self._telem_target1:7.2f} rad  "
            f"({math.degrees(self._telem_target1):6.1f}°)")

    # ── Cleanup ─────────────────────────────────────────────────
    def closeEvent(self, event):
        if self._connected:
            if self._mode == self.MODE_SINE:
                self.cmd_sine_enable(False)
            elif self._mode == self.MODE_CIRCLE:
                self.cmd_circle_enable(False)
            elif self._mode == self.MODE_STABILIZE:
                self.cmd_stab_enable(False)
            self.cmd_set_angles(0.0, 0.0)
            self.close_port()
        event.accept()


if __name__ == "__main__":
    app = QApplication(sys.argv)
    app.setStyle("Fusion")

    # dark palette
    palette = app.palette()
    palette.setColor(palette.Window, QColor(35, 35, 40))
    palette.setColor(palette.WindowText, QColor(210, 210, 215))
    palette.setColor(palette.Base, QColor(30, 30, 35))
    palette.setColor(palette.AlternateBase, QColor(40, 40, 45))
    palette.setColor(palette.Text, QColor(210, 210, 215))
    palette.setColor(palette.Button, QColor(48, 48, 55))
    palette.setColor(palette.ButtonText, QColor(210, 210, 215))
    palette.setColor(palette.Highlight, QColor(0, 140, 220))
    palette.setColor(palette.HighlightedText, QColor(255, 255, 255))
    app.setPalette(palette)

    window = GimbalControlTool()
    window.show()
    sys.exit(app.exec_())
