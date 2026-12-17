#include <math.h>
#include <stdlib.h>
#include <unity.h>

#include "BeatDetector.h"
#include "RingBuffer.h"

void setUp() {}
void tearDown() {}

void test_ring_buffer_keeps_newest_in_order() {
    RingBuffer<int, 3> rb;
    for (int i = 1; i <= 5; i++) rb.push(i);
    TEST_ASSERT_EQUAL(3, rb.size());
    TEST_ASSERT_EQUAL(3, rb[0]);
    TEST_ASSERT_EQUAL(5, rb[2]);
}

// A fake finger: a big steady baseline, a pulse dipping at `bpm`, and some noise.
uint32_t fakeIr(uint32_t tMs, float bpm) {
    float phase = tMs / 60000.0f * bpm;
    float pulse = powf(sinf(M_PI * phase), 8);  // short sharp dips, like a real pulse
    return 120000 - 400 * pulse + 200 * sinf(tMs / 4000.0f) + rand() % 30;
}

void test_detects_steady_heart_rate() {
    BeatDetector d;
    int beats = 0;
    for (uint32_t t = 0; t < 20000; t += 10) beats += d.update(fakeIr(t, 72), t);
    TEST_ASSERT_INT_WITHIN(2, 22, beats);  // 24 in 20 s, minus warm-up
    TEST_ASSERT_FLOAT_WITHIN(1.5, 72, d.bpm());
}

void test_no_finger_means_no_beats() {
    BeatDetector d;
    for (uint32_t t = 0; t < 5000; t += 10) TEST_ASSERT_FALSE(d.update(rand() % 1000, t));
    TEST_ASSERT_FALSE(d.fingerPresent());
    TEST_ASSERT_EQUAL_FLOAT(0, d.bpm());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_ring_buffer_keeps_newest_in_order);
    RUN_TEST(test_detects_steady_heart_rate);
    RUN_TEST(test_no_finger_means_no_beats);
    return UNITY_END();
}
