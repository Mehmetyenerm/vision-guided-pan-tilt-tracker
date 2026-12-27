import cv2
import numpy as np
import serial
import time
import logging

logging.basicConfig(level=logging.INFO, format="%(asctime)s %(levelname)s %(message)s")

# ─── Donanım Ayarları ───────────────────────────────────────────────────────────
SERIAL_PORT   = "/dev/ttyACM0"
BAUD_RATE     = 115200
CAMERA_INDEX  = 0
FRAME_W, FRAME_H = 640, 480

# ─── Servo Başlangıç & Sınırları ────────────────────────────────────────────────
INIT_ANGLE_X, INIT_ANGLE_Y = 160, 90
MIN_ANGLE,    MAX_ANGLE     = 0, 200

# ─── HSV Renk Aralığı (Mavi) ───────────────────────────────────────────────────
LOW_BLUE  = np.array([100, 150,  50])
HIGH_BLUE = np.array([140, 255, 255])

# ─── PID Parametreleri ─────────────────────────────────────────────────────────
Kp, Ki, Kd        = 0.02, 0.00, 0.04
DEAD_ZONE         = 20       # piksel — bu içindeyse motor hareket etmez
MAX_STEP          = 10       # adım sınırlama (step motor için) arttırdıkca hızlanıyor ama nesne durunca saga sola gıtme ıhtımalı de artıyor
INTEGRAL_LIMIT    = 1000     # windup önleme
MIN_CONTOUR_AREA  = 500      # gürültüyü eler


class PIDAxis:
    """Tek bir eksen için PID hesaplayıcı."""

    def __init__(self, kp, ki, kd, integral_limit, max_step):
        self.kp = kp
        self.ki = ki
        self.kd = kd
        #self.dead_zone      = dead_zone
        self.integral_limit = integral_limit
        self.max_step       = max_step

        self.integral   = 0.0
        self.prev_error = 0.0

    def compute(self, error: int,dead_zone: int) -> int:
        """Hatayı alır, sınırlandırılmış servo adımını döndürür."""
        if abs(error) < dead_zone:
            self.integral = 0.0   # windup sıfırla
            return 0

        self.integral   = np.clip(self.integral + error,-self.integral_limit, self.integral_limit)
        derivative      = error - self.prev_error
        self.prev_error = error

        output = self.kp * error + self.ki * self.integral + self.kd * derivative
        return int(np.clip(output, -self.max_step, self.max_step))

def open_serial(port: str, baudrate: int) -> serial.Serial:
    ser = serial.Serial(port=port, baudrate=baudrate, timeout=1)
    logging.info(f"Seri port açıldı: {port} @ {baudrate}")
    return ser


def open_camera(index: int, width: int, height: int) -> cv2.VideoCapture:
    cap = cv2.VideoCapture(index)
    cap.set(cv2.CAP_PROP_FRAME_WIDTH,  width)
    cap.set(cv2.CAP_PROP_FRAME_HEIGHT, height)
    if not cap.isOpened():
        raise RuntimeError(f"Kamera açılamadı: index {index}")
    return cap


def send_angles(ser: serial.Serial, ax: int, ay: int) -> None:
    ser.write(f"x{ax}y{ay}\n".encode())


def find_largest_blob(mask: np.ndarray, min_area: int):
    """
    Maskedeki en büyük konturu bulur.
    Döndürür: (cx, cy) veya None.
    """
    contours, _ = cv2.findContours(mask, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_SIMPLE)
    # RETR_EXTERNAL: iç içe konturları atla → daha hızlı

    best = None
    best_area = min_area
    for cnt in contours:
        area = cv2.contourArea(cnt)
        if area > best_area:
            best_area = area
            best = cnt

    if best is None:
        return None

    x, y, w, h = cv2.boundingRect(best)
    return x + w // 2, y + h // 2, w, h  # merkez


def draw_crosshair(frame, cx, cy):
    rows, cols = frame.shape[:2]
    cv2.line(frame, (cx, 0),    (cx, rows), (0, 255, 0), 2)
    cv2.line(frame, (0,  cy),   (cols, cy), (0, 255, 0), 2)
    cv2.circle(frame, (cx, cy), 6, (0, 255, 0), -1)


def main():
    ser = open_serial(SERIAL_PORT, BAUD_RATE)
    cap = open_camera(CAMERA_INDEX, FRAME_W, FRAME_H)

    angle_x, angle_y = INIT_ANGLE_X, INIT_ANGLE_Y
    ser.write(f"h\n".encode())
    time.sleep(2)
    #ser.write(f"lo\n".encode())
    send_angles(ser, angle_x, angle_y)
    time.sleep(1)           # servolar konuma gitsin

    cx_target = FRAME_W // 2
    cy_target = FRAME_H // 2

    pid_x = PIDAxis(Kp, Ki, Kd, INTEGRAL_LIMIT, MAX_STEP)
    pid_y = PIDAxis(Kp, Ki, Kd, INTEGRAL_LIMIT, MAX_STEP)

    # Gaussian blur kernel — bir kere oluştur, döngü içinde tekrar oluşturma
    blur_ksize = (5, 5)

    logging.info("İzleme başladı. Çıkmak için Q veya ESC.")

    while True:
        ret, frame = cap.read()
        if not ret:
            logging.warning("Kare alınamadı, atlanıyor.")
            continue

        # ── Blob tespiti ──────────────────────────────────────────────────────
        blurred  = cv2.GaussianBlur(frame, blur_ksize, 0)   # gürültü azalt
        hsv      = cv2.cvtColor(blurred, cv2.COLOR_BGR2HSV)
        mask     = cv2.inRange(hsv, LOW_BLUE, HIGH_BLUE)

        # Morfoloji: küçük delikleri kapat → daha sağlam kontur
        kernel   = cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (5, 5))
        mask     = cv2.morphologyEx(mask, cv2.MORPH_CLOSE, kernel)

        blob = find_largest_blob(mask, MIN_CONTOUR_AREA)

        if blob is not None:
            bx, by, bw, bh = blob

            dead_zone_x = int(max(10, bw * 0.3))
            dead_zone_y = int(max(10, bh * 0.3))
            # ── PID ──────────────────────────────────────────────────────────
            step_x = pid_x.compute(bx - cx_target,dead_zone_x)
            step_y = pid_y.compute(by - cy_target,dead_zone_y)

            angle_x = int(np.clip(angle_x - step_x, MIN_ANGLE, MAX_ANGLE))
            angle_y = int(np.clip(angle_y - step_y, MIN_ANGLE, MAX_ANGLE))

            send_angles(ser, angle_x, angle_y)
            draw_crosshair(frame, bx, by)

        # ── Görüntü ──────────────────────────────────────────────────────────
        cv2.putText(frame,
                    f"X:{angle_x:3d}  Y:{angle_y:3d}",
                    (10, 25), cv2.FONT_HERSHEY_SIMPLEX,
                    0.6, (0, 255, 0), 1, cv2.LINE_AA)

        cv2.imshow("Tracker", frame)
        key = cv2.waitKey(10) & 0xFF
        if key in (27, ord("q")):
            break

    cap.release()
    cv2.destroyAllWindows()
    ser.close()
    logging.info("Program sonlandı.")


if __name__ == "__main__":
    main()