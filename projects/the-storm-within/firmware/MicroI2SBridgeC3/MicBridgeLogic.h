#ifndef MIC_BRIDGE_LOGIC_H
#define MIC_BRIDGE_LOGIC_H

#include <stdint.h>
#include <string.h>

namespace mic_bridge {

// One complete I2S stereo frame is eight bytes, even after a partial DMA read.
class StereoFrameDecoder {
 public:
  void reset() { used = 0; }
  bool append(uint8_t byte, int16_t &left) {
    frame[used++] = byte;
    if (used != sizeof(frame)) return false;
    int32_t sample;
    memcpy(&sample, frame, sizeof(sample));
    left = static_cast<int16_t>(sample >> 16);
    used = 0;
    return true;
  }
 private:
  uint8_t frame[8] = {};
  uint8_t used = 0;
};

class Detector {
 public:
  static const uint16_t CALIBRATION_MS = 2000;
  static const uint16_t PULSE_MS = 50;
  static const uint16_t COOLDOWN_MS = 1500;
  static const uint16_t STALE_MS = 100;

  bool pulse = false;
  bool healthy = false;
  bool calibrating = true;
  uint16_t peak = 0, noise = 0, threshold = 30;
  uint32_t events = 0;

  void begin(uint32_t now) {
    events = 0;
    healthy = false;
    startCalibration(now);
    lastWindowAt = now;
  }

  void fail(uint32_t now) {
    healthy = false;
    startCalibration(now);
  }

  void tick(uint32_t now) {
    if (pulse && now - pulseAt >= PULSE_MS) pulse = false;
    if (healthy && now - lastWindowAt >= STALE_MS) fail(now);
  }

  // Driver supplies a fresh 20 ms peak-to-peak window, normalized to 0..1023.
  // Missing/short windows cannot calibrate the detector or generate a pulse.
  void window(uint16_t normalizedPeak, uint16_t samples, uint32_t now) {
    tick(now);
    if (samples < 128) return;
    if (!healthy) { startCalibration(now); healthy = true; }
    lastWindowAt = now;
    peak = normalizedPeak > 1023 ? 1023 : normalizedPeak;
    if (calibrating) {
      if (histogram[peak] < 65535) ++histogram[peak];
      if (calibrationWindows < 65535) ++calibrationWindows;
      if (now - calibrationAt >= CALIBRATION_MS && calibrationWindows >= 20) {
        // Quiet quartile rejects isolated claps during the ambient calibration.
        uint16_t rank = (calibrationWindows + 3) / 4;
        uint32_t total = 0;
        for (uint16_t n = 0; n < 1024; ++n) {
          total += histogram[n];
          if (total >= rank) { noiseQ8 = static_cast<uint32_t>(n) << 8; break; }
        }
        updateThreshold();
        calibrating = false;
        readyForEdge = peak < threshold * 3U / 4U;
      }
      return;
    }

    if (peak < threshold) {
      // Never learn an above-threshold transient as the new ambient baseline.
      const int32_t difference = (static_cast<int32_t>(peak) << 8) - static_cast<int32_t>(noiseQ8);
      noiseQ8 = static_cast<uint32_t>(static_cast<int32_t>(noiseQ8) + difference / 64);
      updateThreshold();
    }
    if (peak < threshold * 3U / 4U) readyForEdge = true;
    if (peak >= threshold) {
      const bool edge = readyForEdge;
      readyForEdge = false;  // Rejected claps are consumed, never queued.
      if (edge && !pulse && (!hasEvent || now - eventAt >= COOLDOWN_MS)) {
        pulse = true;
        pulseAt = eventAt = now;
        hasEvent = true;
        ++events;
      }
    }
  }

 private:
  uint16_t histogram[1024] = {};
  uint16_t calibrationWindows = 0;
  uint32_t calibrationAt = 0, lastWindowAt = 0, pulseAt = 0, eventAt = 0;
  uint32_t noiseQ8 = 0;
  bool readyForEdge = false, hasEvent = false;

  void startCalibration(uint32_t now) {
    pulse = false;
    calibrating = true;
    readyForEdge = false;
    hasEvent = false;
    peak = noise = 0;
    threshold = 30;
    noiseQ8 = 0;
    calibrationWindows = 0;
    calibrationAt = now;
    memset(histogram, 0, sizeof(histogram));
  }
  void updateThreshold() {
    noise = static_cast<uint16_t>(noiseQ8 >> 8);
    const uint32_t value = 4UL * noise + 10;
    threshold = value > 1023 ? 1023 : value < 30 ? 30 : static_cast<uint16_t>(value);
  }
};

}  // namespace mic_bridge
#endif
