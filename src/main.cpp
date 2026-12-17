// HRM firmware: read a MAX30102, detect heartbeats, remember them, stream everything.
//
// Wire format: one JSON object per line ("JSON Lines"), so any client -- a Python
// script today, a web page or BLE app tomorrow -- can parse it with one call.
//   {"t":1230,"ir":112345,"red":98765}   a raw sample, 100 per second
//   {"t":1230,"bpm":72.4}                 a detected heartbeat
//   {"t":1230,"finger":false}             finger put on / taken off the sensor
// Send the character 'h' to get the remembered beats replayed, oldest first.

#include <Arduino.h>
#include <Wire.h>
#include <MAX30105.h>  // SparkFun's driver; the MAX30102 is the same chip minus one LED

#include "BeatDetector.h"
#include "RingBuffer.h"

constexpr int kSdaPin = 8;  // the ESP32-S3 can route I2C to almost any pin; 8/9 are its defaults
constexpr int kSclPin = 9;
constexpr uint32_t kSampleRateHz = 100;

struct Beat {
    uint32_t t;
    float bpm;
};

MAX30105 sensor;
BeatDetector detector;
RingBuffer<Beat, 1024> beats;  // the last ~15 minutes of heartbeats, ~8 KB of RAM
uint32_t sampleCount = 0;

// Timestamps come from counting samples, not from millis(): the sensor's own
// clock decides when samples are taken, and the FIFO hands them over in batches.
uint32_t nowMs() { return sampleCount * 1000 / kSampleRateHz; }

void printBeat(Print& out, const Beat& b) {
    out.printf("{\"t\":%lu,\"bpm\":%.1f}\n", (unsigned long)b.t, b.bpm);
}

void setup() {
    Serial.begin(921600);
    Wire.begin(kSdaPin, kSclPin);

    while (!sensor.begin(Wire, I2C_SPEED_FAST)) {
        Serial.println("{\"error\":\"MAX30102 not found - check wiring\"}");
        delay(1000);
    }
    // LED current 0x1F (~6 mA), average 4 readings, Red+IR, 400 Hz raw -> 100 Hz out,
    // 411 us pulse width (18-bit resolution), 4096 nA full-scale ADC range.
    sensor.setup(0x1F, 4, 2, 400, 411, 4096);
}

void loop() {
    sensor.check();  // pull any new samples out of the sensor's FIFO over I2C

    while (sensor.available()) {
        uint32_t ir = sensor.getFIFOIR(), red = sensor.getFIFORed();
        sensor.nextSample();
        sampleCount++;
        uint32_t t = nowMs();

        Serial.printf("{\"t\":%lu,\"ir\":%lu,\"red\":%lu}\n", (unsigned long)t, (unsigned long)ir,
                      (unsigned long)red);

        bool hadFinger = detector.fingerPresent();
        if (detector.update(ir, t)) {
            Beat b{t, detector.bpm()};
            beats.push(b);
            printBeat(Serial, b);
        }
        if (detector.fingerPresent() != hadFinger) {
            Serial.printf("{\"t\":%lu,\"finger\":%s}\n", (unsigned long)t, hadFinger ? "false" : "true");
        }
    }

    if (Serial.available() && Serial.read() == 'h') {
        for (size_t i = 0; i < beats.size(); i++) printBeat(Serial, beats[i]);
    }
}
