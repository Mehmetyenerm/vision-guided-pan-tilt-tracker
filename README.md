# Vision-Guided Pan-Tilt Tracker

## Overview

Vision-Guided Pan-Tilt Tracker follows the largest blue region in a camera frame and moves a two-axis pan-tilt mechanism to reduce the region's offset from the image center. The Python application performs color segmentation and PID-based position correction, then sends axis commands over USB serial to an Arduino M0 Pro. The firmware controls one NEMA 17 stepper motor per TB6600 driver and uses an endstop on each axis for homing. This is color-based tracking; it does not identify or classify objects.

The hardware setup comprises an Arduino M0 Pro, two TB6600 drivers, two NEMA 17 stepper motors, two endstops, and a relay for the laser output. The motor-driver supply is 12 V or 24 V, depending on the build configuration.

## Features

- Captures frames from an OpenCV camera device.
- Segments blue regions using a configurable HSV range.
- Reduces image noise with Gaussian blur and morphological closing.
- Selects the largest external contour above a minimum area threshold.
- Estimates the selected region's center from its bounding rectangle.
- Applies independent PID-style corrections for horizontal and vertical image error, with a size-dependent dead zone and bounded output.
- Sends both axis positions over serial to the firmware.
- Supports firmware commands for axis movement, homing, stopping, and changing a digital output.
- Displays the camera view with the detected center and current commanded angles.

## Technologies & Libraries

| Technology | Use |
| --- | --- |
| Python 3 | Camera processing, tracking, and serial communication |
| OpenCV (`opencv-python`) | Camera capture, filtering, color conversion, contours, and display |
| NumPy | HSV thresholds, clipping, and numeric calculations |
| pySerial | Serial communication with the controller |
| Arduino-compatible C++ | Stepper control and serial command handling |
| AccelStepper | Step/direction motor control in the firmware |

`time` and `logging` are part of the Python standard library.

## Repository Structure

| Path | Description |
| --- | --- |
| `pan_tilt_tracker.py` | Python camera tracking, image processing, PID-style correction, and serial client |
| `arduino_m0.ino` | Firmware for two stepper axes, endstops, serial commands, and a digital output |
| `requirements.txt` | Python package requirements and installation notes |
| `overview_photo.png` | Photograph of the prototype hardware; not a processed tracking result |

## Requirements

- Python 3 and `pip`
- A camera accessible to OpenCV
- A serial device compatible with the configured port and baud rate
- Arduino M0 Pro with a board core that provides `SerialUSB`
- The AccelStepper library for the firmware
- A graphical desktop session for the OpenCV preview window
- Two TB6600 stepper drivers with one NEMA 17 stepper motor per driver, two endstops, the relay module described above, and a reported 12 V or 24 V motor-driver supply

The firmware establishes logical signal assignments, but the repository does not document power wiring, which motor-supply voltage (12 V or 24 V) is in use, driver input configuration, endstop contact type, relay load wiring, or calibrated motor-to-angle relationships. Confirm the selected supply matches the driver and motor specifications, and verify electrical compatibility before use. In particular, verify that the TB6600 control inputs are compatible with the Arduino M0 Pro's 3.3 V logic; do not infer this from the pin map.

## Hardware Signal Map

The diagram below maps firmware pins to functional blocks and shows one NEMA 17 motor per TB6600. Each motor is connected to its driver's A+, A−, B+, and B− motor-output terminals. It is a **functional wiring overview, not a complete electrical schematic**: power wiring, the selected 12 V or 24 V supply, grounds, TB6600 control-input polarity/current, endstop contact wiring, motor lead/coil identification, and relay contacts are intentionally not inferred.

```mermaid
flowchart LR
    M0["Arduino M0 Pro<br/>arduino_m0.ino"]

    subgraph X["X axis"]
        XDRV["TB6600 driver"]
        XMOTOR["NEMA 17 motor"]
        XDRV -- "A+, A−, B+, B−" --> XMOTOR
    end

    subgraph Y["Y axis"]
        YDRV["TB6600 driver"]
        YMOTOR["NEMA 17 motor"]
        YDRV -- "A+, A−, B+, B−" --> YMOTOR
    end

    XSTOP["X endstop"]
    YSTOP["Y endstop"]
    RELAY["Relay module<br/>laser load details unspecified"]

    M0 -- "D3: PUL" --> XDRV
    M0 -- "D5: DIR" --> XDRV
    M0 -- "D4: PUL" --> YDRV
    M0 -- "D7: DIR" --> YDRV
    XSTOP -- "signal to D6" --> M0
    YSTOP -- "signal to D11" --> M0
    M0 -- "D8: digital output" --> RELAY
```

| Arduino M0 Pro pin | Firmware name | Assigned function |
| --- | --- | --- |
| D3 | `PUL_PIN` | X-axis TB6600 step/pulse signal |
| D5 | `DIR_PIN_X` | X-axis TB6600 direction signal |
| D6 | `ENDSTOP_X` | X-axis endstop input |
| D4 | `STEP_PIN_Y` | Y-axis TB6600 step/pulse signal |
| D7 | `DIR_PIN_Y` | Y-axis TB6600 direction signal |
| D11 | `ENDSTOP_Y` | Y-axis endstop input |
| D8 | `Laser_Pin` | Relay control output; relay/load wiring is unspecified |

Both endstop pins are configured as `INPUT_PULLUP`, while the firmware considers a `HIGH` reading to mean that an endstop is active. Check this logic against the actual endstop contact wiring; the code alone does not establish which contact (normally open or normally closed) is connected.

## Installation

### Python environment

From the repository root:

```bash
python3 -m venv .venv
source .venv/bin/activate
python -m pip install --upgrade pip
python -m pip install -r requirements.txt
```

On Windows, activate the environment with:

```powershell
.venv\Scripts\Activate.ps1
```

### Firmware dependencies

Install the AccelStepper library and select the Arduino M0 Pro board/core in the Arduino development environment. The sketch uses `SerialUSB`; the selected core must provide this interface. The repository does not specify a firmware upload procedure.

## Usage

### Validate Python syntax

This command checks the Python file without starting the camera or communicating with hardware:

```bash
python -m py_compile pan_tilt_tracker.py
```

The Python entry point is:

```bash
python pan_tilt_tracker.py
```

Running it starts the camera-and-serial control loop: the program opens the configured serial device and camera, sends a homing command followed by initial positions, and then sends position updates when a qualifying blue region is detected. It can move connected hardware. Do not run it unless the system has been reviewed and made safe for controlled laboratory testing; the source does not implement a comprehensive hardware safety interlock or emergency-stop procedure.

The application displays a window titled `Tracker`. Press **Q** or **Esc** to leave the loop. The current source releases the camera and serial resources on this normal exit path.

### Firmware serial protocol

The sketch reads newline-terminated serial commands at 115200 baud. Its parser supports:

| Command form | Firmware behavior |
| --- | --- |
| `X<degrees>` | Set the X-axis target |
| `Y<degrees>` | Set the Y-axis target |
| `X<degrees>Y<degrees>` or `Y<degrees>X<degrees>` | Set both axis targets in the same command |
| `H` | Home X and then Y |
| `HX` / `HY` | Home one axis |
| `S` | Request both motors to stop |
| `LO` / `LC` | Set the digital output on pin 8 LOW / HIGH |

Movement targets are accepted only after the corresponding axis has been homed and are checked against the firmware's 0–335 degree range. The digital output's connection and active behavior are hardware-dependent and are not documented in this repository.

## Methodology

### Image processing and blob selection

For each captured BGR frame, the Python application:

1. Applies a 5 × 5 Gaussian blur.
2. Converts the blurred frame to HSV color space.
3. Creates a binary mask using the inclusive lower and upper blue thresholds.
4. Applies morphological closing with a 5 × 5 elliptical structuring element to close small gaps.
5. Retrieves external contours and chooses the largest contour with area greater than the configured minimum.
6. Uses the selected contour's axis-aligned bounding rectangle as the region estimate; its center is used as the observed image position.

This is color-based blob tracking, not semantic object recognition. Detection depends on lighting, camera characteristics, and the configured HSV range.

### Position correction

The horizontal and vertical pixel errors are measured from the frame center. Each axis has a `PIDAxis` instance that accumulates a bounded integral term and computes a correction from proportional, integral, and derivative terms. The current integral gain is zero. When the error falls inside a dead zone derived from the detected bounding-box size (at least 10 pixels), the controller returns zero and clears its integral. The resulting integer correction is limited by `MAX_STEP`; the application subtracts it from the current commanded angle and clips the command to the configured software range.

The firmware converts degrees to steps using separate constants for X and Y. These are source-code scale factors, not documented calibration measurements.

## Results

The photo below shows the prototype hardware. No tracked-frame examples, quantitative tracking metrics, or performance benchmarks are included.

![Prototype hardware overview](overview_photo.png)

## Configuration

The current settings are constants in `pan_tilt_tracker.py` and `arduino_m0.ino`; there is no separate configuration file or command-line interface.

| Setting | Default | Description |
| --- | --- | --- |
| `SERIAL_PORT` | `/dev/ttyACM0` | Serial device opened by the Python application |
| `BAUD_RATE` | `115200` | Serial communication speed |
| `CAMERA_INDEX` | `0` | OpenCV camera device index |
| `FRAME_W`, `FRAME_H` | `640`, `480` | Requested capture dimensions |
| `INIT_ANGLE_X`, `INIT_ANGLE_Y` | `160`, `90` | Initial position commands after homing |
| `MIN_ANGLE`, `MAX_ANGLE` | `0`, `200` | Python-side command clipping range |
| `LOW_BLUE`, `HIGH_BLUE` | `[100, 150, 50]`, `[140, 255, 255]` | HSV segmentation thresholds |
| `Kp`, `Ki`, `Kd` | `0.02`, `0.00`, `0.04` | PID-style gains |
| `MAX_STEP` | `10` | Maximum correction magnitude per update |
| `INTEGRAL_LIMIT` | `1000` | Integral accumulator limit |
| `MIN_CONTOUR_AREA` | `500` | Minimum contour area for detection |
| Firmware axis range | `0`–`335` degrees | Per-axis target bounds in the sketch |
| Firmware scale factors | X: `8300/360`; Y: `6400/360` steps/degree | Degree-to-step conversion constants |
| Firmware pin map | See [Hardware Signal Map](#hardware-signal-map) | Step/direction, endstop, and relay-control signal assignments |

The Python software limit (0–200) and firmware target limit (0–335) differ. The application also labels the initial values as servo angles in comments, while the firmware controls stepper motors. These values should not be assumed to represent calibrated physical angles.

## Future Improvements

- Move hardware and vision settings into a validated configuration interface.
- Add camera/serial cleanup for exceptions and failed initialization.
- Add focused tests for HSV segmentation, contour selection, command parsing, and PID behavior.
- Document supported controller boards, wiring, calibration, and reproducible test conditions.
- Add explicit hardware safety mechanisms and a documented stop procedure before use with moving hardware.
- Collect representative tracking examples and quantitative measurements under documented conditions.

## Contributing

Contributions that improve correctness, reproducibility, documentation, and safe laboratory operation are welcome.

1. Fork the repository and create a focused feature branch.
2. Keep changes scoped and document any hardware assumptions.
3. Run the syntax check above and any relevant tests.
4. Open a pull request describing the change, validation performed, and any hardware-dependent limitations.

## Project Coverage

The prototype is visible in the photo galleries accompanying these Sivas Cumhuriyet University Faculty of Engineering news reports:

- [Yandex Türkiye CEO Alexander Popovskiy visits the Faculty of Engineering](https://muhendislik.cumhuriyet.edu.tr/haber/17554-yandex-turkiye-ceosu-alexander-popovskiyden-sivas-cumhuriyet-universitesi-muhendislik-fakultesine-isbirligi-ziyareti) — April 28, 2026
- [HÜRKUŞ experimental test pilot Murat Özpala visits the Faculty of Engineering](https://muhendislik.cumhuriyet.edu.tr/haber/17659-hurkus-deneysel-test-pilotu-murat-ozpala-muhendislik-fakultesini-ziyaret-etti) — April 30, 2026

## License

This project is licensed under the **GNU General Public License v3.0 only**. See [LICENSE](LICENSE) for the full license text.
