# HRM

A heart rate monitor: an ESP32-S3 reads a MAX30102 optical sensor, detects heartbeats,
remembers recent ones, and streams everything to whatever is listening.

## Wiring

| MAX30102 | ESP32-S3 DevKitC-1 |
|----------|--------------------|
| VIN      | 3V3                |
| GND      | GND                |
| SDA      | GPIO 8             |
| SCL      | GPIO 9             |

`INT`, `IRD` and `RD` can stay unconnected. Plug the USB cable into the board's
**UART** port (the one wired to the CH343P serial chip), not the native-USB one.

## Run it

Install [PlatformIO](https://platformio.org/install/cli) (`pip install platformio`), then:

```bash
pio run -t upload        # build and flash
pio device monitor       # raw JSON lines
python tools/monitor.py /dev/cu.usbserial-XXXX   # live BPM + waveform (needs pyserial)
pio test -e native       # the beat detector's tests, run on your laptop
```

## How it works

**The sensor.** Your blood absorbs light. With every heartbeat a little more blood squeezes
into the capillaries of your fingertip, so a little less of the sensor's infrared light
bounces back to its photodiode. That tiny, rhythmic dip -- under 1% of the reading -- is
the whole signal. This is *photoplethysmography* (PPG). The red LED is there for
blood-oxygen (SpO2), which compares how red and IR are absorbed; we stream it, but don't
use it yet.

**The pipeline**, in [`BeatDetector.h`](lib/hrm/BeatDetector.h):

1. *Remove DC.* A slow moving average follows the big steady baseline; subtracting it
   leaves just the pulse wave.
2. *Smooth.* A light low-pass filter knocks off sample-to-sample noise.
3. *Detect.* A Schmitt trigger: arm when the wave dips below `-h`, count a beat when it
   rises above `+h`. The gap between thresholds (hysteresis) stops noise near zero from
   counting as many beats, and `h` scales with the signal's own size.
4. *Rate.* BPM is the average of the last four beat-to-beat intervals, ignoring anything
   faster than 200 or slower than 30 BPM.

**Memory.** A `RingBuffer` keeps the last 1024 beats (~15 minutes) in 8 KB of RAM, with no
heap allocation. Send `h` over serial to replay them.

**Streaming.** One JSON object per line:

```
{"t":1230,"ir":112345,"red":98765}    raw sample, 100 per second
{"t":1230,"bpm":72.4}                 heartbeat
{"t":1230,"finger":true}              finger placed / removed
```

`t` is milliseconds since boot, counted from samples rather than the CPU clock, because
the sensor's clock is what decided when each sample was taken.

## Layout

```
src/main.cpp          hardware glue: sensor in, JSON out
lib/hrm/              pure logic, no Arduino: BeatDetector, RingBuffer
test/test_hrm/        tests for lib/hrm with a synthetic pulse
tools/monitor.py      laptop-side viewer
```
