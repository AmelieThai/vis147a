#include "../MicBridgeLogic.h"
#include <stdint.h>
#include <stdio.h>

static int passed = 0, failed = 0;
struct Failure { const char *expression; int line; };
#define REQUIRE(x) do { if (!(x)) throw Failure{#x, __LINE__}; } while (0)
template<typename F> static void test(const char *name, F body) {
  try { body(); ++passed; printf("PASS %s\n", name); }
  catch (const Failure &e) { ++failed; printf("FAIL %s: %s at line%d\n", name, e.expression, e.line); }
}
static uint32_t calibrate(mic_bridge::Detector &d, uint32_t at = 0, uint16_t ambient = 5) {
  d.begin(at);
  for (uint32_t n = 0; n <= 100; ++n) {
    d.window(ambient, 320, at + n * 20U);
    REQUIRE(!d.pulse);
  }
  REQUIRE(d.healthy && !d.calibrating);
  return at + 2000U;
}
int main() {
  test("boot and invalid windows remain quiet", [] {
    mic_bridge::Detector d; d.begin(0);
    for (uint32_t t=0; t<4000; t+=20) { d.window(1023,127,t); REQUIRE(!d.pulse && !d.healthy && d.calibrating); }
    REQUIRE(d.events==0);
  });
  test("calibration starts at first valid audio rather than boot", [] {
    mic_bridge::Detector d; d.begin(0);
    for(uint32_t t=5000;t<7000;t+=20) { d.window(5,320,t); REQUIRE(d.calibrating && !d.pulse); }
    d.window(5,320,7000); REQUIRE(!d.calibrating && d.healthy && d.events==0);
  });
  test("continuous ambient silence produces no false event", [] {
    mic_bridge::Detector d; uint32_t t=calibrate(d);
    for(unsigned i=0;i<10000;++i) { t+=20; d.window(static_cast<uint16_t>(i%6),320,t); REQUIRE(!d.pulse && d.events==0 && d.threshold>=30 && d.threshold<=1023); }
  });
  test("isolated calibration claps do not poison quiet baseline", [] {
    mic_bridge::Detector d; d.begin(0);
    for(unsigned i=0;i<=100;++i) { d.window(i%7==0?900:5,320,i*20U); REQUIRE(!d.pulse); }
    REQUIRE(!d.calibrating && d.noise<=6 && d.threshold<=35 && d.events==0);
  });
  test("one fresh loud edge emits a pulse bounded to fifty ms", [] {
    mic_bridge::Detector d; uint32_t t=calibrate(d)+20; d.window(800,320,t);
    REQUIRE(d.pulse && d.events==1); d.tick(t+49); REQUIRE(d.pulse);
    d.tick(t+50); REQUIRE(!d.pulse && d.healthy);
  });
  test("new sound during pulse cannot extend or queue it", [] {
    mic_bridge::Detector d; uint32_t t=calibrate(d)+20; d.window(800,320,t);
    d.window(0,320,t+20); d.window(900,320,t+40);
    d.tick(t+50); REQUIRE(!d.pulse && d.events==1);
    for(unsigned i=3;i<=90;++i) d.window(900,320,t+i*20U);
    REQUIRE(!d.pulse && d.events==1);
  });
  test("cooldown consumes an edge and held high never restarts later", [] {
    mic_bridge::Detector d; uint32_t t=calibrate(d)+20; d.window(800,320,t);
    d.window(0,320,t+20);
    for(unsigned i=2;i<=80;++i) d.window(900,320,t+i*20U);
    REQUIRE(d.events==1 && !d.pulse);
    d.window(0,320,t+1620);d.window(900,320,t+1640);
    REQUIRE(d.events==2 && d.pulse);
  });
  test("cooldown accepts a new low-to-high edge at its exact deadline", [] {
    mic_bridge::Detector d;uint32_t t=calibrate(d)+20;d.window(800,320,t);
    for(unsigned i=1;i<75;++i)d.window(0,320,t+i*20U);
    d.window(800,320,t+1500);REQUIRE(d.events==2 && d.pulse);
  });
  test("above-threshold transients never train the ambient noise upwards", [] {
    mic_bridge::Detector d; uint32_t t=calibrate(d); const uint16_t baseline=d.threshold;
    for(unsigned i=1;i<=200;++i)d.window(900,320,t+i*20U);
    REQUIRE(d.threshold==baseline && d.noise==5 && d.events==1);
  });
  test("missing audio fails closed at one hundred ms", [] {
    mic_bridge::Detector d;uint32_t t=calibrate(d);d.tick(t+99);REQUIRE(d.healthy);
    d.tick(t+100);REQUIRE(!d.healthy && d.calibrating && !d.pulse);
    d.window(900,320,t+120);REQUIRE(d.healthy && d.calibrating && !d.pulse && d.events==0);
  });
  test("short audio windows cannot keep a stale detector alive", [] {
    mic_bridge::Detector d;uint32_t t=calibrate(d);
    for(unsigned i=1;i<=5;++i)d.window(900,127,t+i*20U);
    REQUIRE(!d.healthy && d.calibrating && !d.pulse && d.events==0);
  });
  test("explicit driver failure cancels pulse and recovery recalibrates", [] {
    mic_bridge::Detector d;uint32_t t=calibrate(d)+20;d.window(900,320,t);REQUIRE(d.pulse);
    d.fail(t+1);REQUIRE(!d.pulse && !d.healthy && d.calibrating);
    for(unsigned i=0;i<100;++i){d.window(5,320,t+20+i*20U);REQUIRE(d.calibrating && !d.pulse);}
    d.window(5,320,t+2020);REQUIRE(!d.calibrating && !d.pulse);
    d.window(900,320,t+2040);REQUIRE(d.events==2 && d.pulse);
  });
  test("ADC-like peak inputs clamp and never exceed table or threshold bounds", [] {
    mic_bridge::Detector d;uint32_t t=calibrate(d,0,65535);
    REQUIRE(d.peak==1023 && d.threshold==1023 && !d.pulse);
    for(unsigned i=1;i<=500;++i){d.window(static_cast<uint16_t>(i%2?65535:0),320,t+i*20U);REQUIRE(d.peak<=1023 && d.threshold>=30 && d.threshold<=1023);}
  });
  test("calibration pulse and stale timing survive uint32 rollover", [] {
    mic_bridge::Detector d;uint32_t t=calibrate(d,UINT32_MAX-1000U)+20U;
    d.window(800,320,t);REQUIRE(d.pulse);d.tick(t+49U);REQUIRE(d.pulse);d.tick(t+50U);REQUIRE(!d.pulse);
    d.tick(t+100U);REQUIRE(!d.healthy && d.calibrating);
  });
  test("stereo decoder emits only complete eight-byte frames and ignores right slot", [] {
    mic_bridge::StereoFrameDecoder d;int16_t sample=123;
    const uint8_t data[16]={0xAA,0xBB,0x34,0x12,0xFF,0xFF,0xFF,0x7F,0,0,0,0x80,1,2,3,4};
    for(unsigned i=0;i<16;++i){bool ready=d.append(data[i],sample);REQUIRE(ready==(i==7 || i==15));if(i==7)REQUIRE(sample==0x1234);if(i==15)REQUIRE(sample==-32768);}
  });
  test("decoder reset discards a partial frame and preserves signed MSB samples", [] {
    mic_bridge::StereoFrameDecoder d;int16_t sample=0;d.append(7,sample);d.append(8,sample);d.reset();
    const uint8_t data[8]={0,0,0xFF,0xFF,9,8,7,6};
    for(unsigned i=0;i<8;++i){bool ready=d.append(data[i],sample);REQUIRE(ready==(i==7));}
    REQUIRE(sample==-1);
  });
  printf("%d properties passed, %d failed\n",passed,failed);return failed?1:0;
}
