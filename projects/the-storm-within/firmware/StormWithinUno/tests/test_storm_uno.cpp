// Host-only behavioural properties for rainbow + three-second storm.
// No Arduino runtime, serial port, GPIO, microphone or physical LEDs.
#include "../StormLogicUno.h"
#include <stdint.h>
#include <stdio.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"%s:%d %s\n",__FILE__,__LINE__,#x);throw #x; } } while(0)
struct Rig {
  storm_uno::Controller c; uint32_t now; uint16_t pot,mic;
  Rig(uint32_t at=100,uint16_t knob=0,uint16_t pulse=0):now(at),pot(knob),mic(pulse){c.begin(now,pot,mic);}
  void step(){++now;c.update(now,pot,mic);}
  void advance(uint32_t ms){for(uint32_t i=0;i<ms;++i)step();}
  void arm(){pot=0;advance(300);CHECK(c.armed && c.mode==storm_uno::REPOS);}
  void arc(uint16_t knob=500){pot=knob;advance(500);CHECK(c.mode==storm_uno::ARC_EN_CIEL);}
  uint32_t clap(){mic=0;advance(20);mic=615;advance(10);CHECK(c.mode==storm_uno::ORAGE);return now;}
};
static bool same(const storm_uno::Pixel &a,const storm_uno::Pixel &b){return a.r==b.r && a.g==b.g && a.b==b.b;}
static bool equal(const storm_uno::Outputs &a,const storm_uno::Outputs &b){for(unsigned i=0;i<8;++i)if(!same(a.pixels[i],b.pixels[i]))return false;return true;}
static bool quiet(const storm_uno::Outputs &o){if(o.soundHz)return false;for(const auto &p:o.pixels)if(p.r||p.g||p.b)return false;return true;}
static void distinct(const storm_uno::Outputs &o){for(unsigned i=0;i<8;++i){CHECK(o.pixels[i].r||o.pixels[i].g||o.pixels[i].b);for(unsigned j=i+1;j<8;++j)CHECK(!same(o.pixels[i],o.pixels[j]));}}
static void boot_requires_knob_ground(){
  const uint16_t values[]={200,500,1023,65535};
  for(uint16_t p:values){Rig r(100,p);CHECK(!r.c.armed && quiet(r.c.out));
    for(unsigned i=0;i<6000;++i){r.mic=(i%400<50)?615:0;r.step();CHECK(!r.c.armed && quiet(r.c.out));}
    r.mic=0;r.arm();r.arc();distinct(r.c.out);}
}
static void stop_is_latched_until_ground_return(){
  Rig r;r.arm();r.arc();r.clap();r.c.stop(r.now);CHECK(!r.c.armed && quiet(r.c.out));
  r.advance(6000);CHECK(!r.c.armed && quiet(r.c.out));r.pot=200;r.advance(1000);CHECK(!r.c.armed && quiet(r.c.out));
  r.arm();r.arc();CHECK(!r.c.flashActive() && !r.c.out.soundHz);r.mic=0;r.advance(20);r.mic=615;r.advance(10);CHECK(r.c.mode==storm_uno::ORAGE);
}
static void minimum_stops_rainbow_and_storm_on_next_sample(){
  Rig r;r.arm();r.arc();r.pot=48;r.advance(10);CHECK(r.c.mode==storm_uno::REPOS && quiet(r.c.out));
  r.arc();r.clap();r.pot=0;r.advance(10);CHECK(r.c.mode==storm_uno::REPOS && quiet(r.c.out));r.advance(4000);CHECK(quiet(r.c.out));
}
static void knob_hysteresis_does_not_chatter_at_off_boundary(){
  Rig r;r.arm();r.pot=79;r.advance(1000);CHECK(r.c.mode==storm_uno::REPOS);
  r.pot=80;r.advance(500);CHECK(r.c.mode==storm_uno::ARC_EN_CIEL);
  r.pot=64;r.advance(500);CHECK(r.c.mode==storm_uno::ARC_EN_CIEL);
  r.pot=48;r.advance(10);CHECK(quiet(r.c.out));r.pot=64;r.advance(500);CHECK(r.c.mode==storm_uno::REPOS);
}
static void rainbow_has_eight_simultaneously_distinct_colors(){
  const uint16_t values[]={150,500,1000};
  for(uint16_t p:values){Rig r;r.arm();r.arc(p);for(unsigned i=0;i<100;++i){distinct(r.c.out);CHECK(!r.c.out.soundHz);r.advance(20);}}
}
static void rainbow_moves_without_any_automatic_storm(){
  Rig r;r.arm();r.arc();const auto first=r.c.out;r.advance(500);CHECK(!equal(first,r.c.out));
  for(unsigned i=0;i<20000;++i){r.step();CHECK(r.c.mode==storm_uno::ARC_EN_CIEL && !r.c.flashActive() && !r.c.out.soundHz);}
}
static void knob_changes_palette_and_animation_speed(){
  Rig slow,fast;slow.arm();fast.arm();slow.arc(150);fast.arc(950);CHECK(!equal(slow.c.out,fast.c.out));
  unsigned slowChanges=0,fastChanges=0;
  for(unsigned i=0;i<100;++i){auto a=slow.c.out,b=fast.c.out;slow.advance(10);fast.advance(10);slowChanges+=!equal(a,slow.c.out);fastChanges+=!equal(b,fast.c.out);}
  CHECK(slowChanges>0 && fastChanges>slowChanges);
}
static void microphone_hysteresis_does_not_filter_a_short_pulse(){
  Rig r;r.arm();r.arc();r.mic=409;r.advance(10);CHECK(!r.c.micHigh && r.c.mode==storm_uno::ARC_EN_CIEL);
  r.mic=410;r.advance(10);CHECK(r.c.micHigh && r.c.micRaw==410 && r.c.mode==storm_uno::ORAGE);
  r.mic=201;r.advance(10);CHECK(r.c.micHigh);r.mic=200;r.advance(10);CHECK(!r.c.micHigh);r.mic=409;r.advance(10);CHECK(!r.c.micHigh);
}
static void pulse50ms_causes_one_storm_then_returns_at3seconds(){
  Rig r;r.arm();r.arc();const uint32_t at=r.clap();r.advance(40);r.mic=0;r.advance(10);CHECK(r.now-at==50);
  while(r.now-at<2999){r.step();CHECK(r.c.mode==storm_uno::ORAGE);}
  r.step();CHECK(r.now-at==3000 && r.c.mode==storm_uno::ARC_EN_CIEL && !r.c.out.soundHz);distinct(r.c.out);
  r.advance(4000);CHECK(r.c.mode==storm_uno::ARC_EN_CIEL);
}
static void storm_has_three_bounded_glows_and_audio_bursts(){
  Rig r;r.arm();r.arc();const uint32_t at=r.clap();r.mic=0;
  bool glow=r.c.flashActive(),tone=r.c.out.soundHz!=0;CHECK(glow && tone);
  unsigned starts=1,tones=1,ends=0,toneEnds=0;uint32_t glowAt=at,toneAt=at;
  for(unsigned i=1;i<=3000;++i){r.step();bool nextGlow=r.c.flashActive(),nextTone=r.c.out.soundHz!=0;
    if(nextGlow&&!glow){CHECK(r.now-at==1000 || r.now-at==2000);glowAt=r.now;++starts;}
    if(!nextGlow&&glow){CHECK(r.now-glowAt==240);++ends;}
    if(nextTone&&!tone){toneAt=r.now;++tones;}
    if(!nextTone&&tone){CHECK(r.now-toneAt<=160 && r.now-toneAt>=150);++toneEnds;}
    if(nextTone)CHECK(nextGlow && r.c.out.soundHz>=650 && r.c.out.soundHz<=1090);
    glow=nextGlow;tone=nextTone;
  }
  CHECK(starts==3 && ends==3 && tones==3 && toneEnds==3 && r.c.mode==storm_uno::ARC_EN_CIEL);
}
static void pot_motion_during_storm_does_not_select_early_return(){
  Rig r;r.arm();r.arc();const uint32_t at=r.clap();r.mic=0;r.advance(500);r.pot=1023;r.advance(1000);CHECK(r.c.mode==storm_uno::ORAGE);
  r.pot=150;r.advance(1000);CHECK(r.c.mode==storm_uno::ORAGE);r.advance(3000-(r.now-at));CHECK(r.c.mode==storm_uno::ARC_EN_CIEL);distinct(r.c.out);
}
static void busy_clap_is_consumed_and_never_queued(){
  Rig r;r.arm();r.arc();uint32_t at=r.clap();r.mic=0;r.advance(1200);r.mic=615;r.advance(2000);CHECK(r.now-at==3200 && r.c.mode==storm_uno::ARC_EN_CIEL);
  r.advance(1000);CHECK(r.c.mode==storm_uno::ARC_EN_CIEL);r.mic=0;r.advance(20);r.mic=615;r.advance(10);CHECK(r.c.mode==storm_uno::ORAGE);
}
static void held_high_never_restarts_without_new_low(){
  Rig r;r.arm();r.arc();r.clap();r.advance(6000);CHECK(r.c.mode==storm_uno::ARC_EN_CIEL && !r.c.out.soundHz);
  r.mic=0;r.advance(20);r.mic=615;r.advance(10);CHECK(r.c.mode==storm_uno::ORAGE);
}
static void pulse_in_rest_is_not_replayed_when_knob_turns_on(){
  Rig r;r.arm();r.mic=615;r.advance(50);CHECK(quiet(r.c.out));r.arc();CHECK(r.c.mode==storm_uno::ARC_EN_CIEL && !r.c.flashActive());
  r.mic=0;r.advance(20);r.mic=615;r.advance(10);CHECK(r.c.mode==storm_uno::ORAGE);
}
static void minimum_wins_over_a_simultaneous_new_clap(){
  Rig r;r.arm();r.arc();r.pot=48;r.mic=615;r.advance(10);CHECK(r.c.mode==storm_uno::REPOS && quiet(r.c.out));r.arc();CHECK(r.c.mode==storm_uno::ARC_EN_CIEL);
}
static void storm_duration_and_stop_survive_millis_rollover(){
  Rig r(UINT32_MAX-1000U);r.arm();r.arc();uint32_t at=r.clap();r.mic=0;
  r.advance(2990);CHECK(r.c.mode==storm_uno::ORAGE);r.advance(10);CHECK(r.now-at==3000 && r.c.mode==storm_uno::ARC_EN_CIEL);
  r.mic=615;r.advance(10);CHECK(r.c.mode==storm_uno::ORAGE);r.c.stop(r.now);r.advance(5000);CHECK(!r.c.armed && quiet(r.c.out));
}
static void adc_inputs_clamp_and_rest_stays_quiet(){
  Rig r(100,65535,65535);CHECK(r.c.potFiltered==1023 && r.c.micRaw==1023);r.mic=0;r.arm();r.pot=65535;r.mic=65535;r.advance(500);CHECK(r.c.potFiltered<=1023 && r.c.micRaw<=1023);
  r.pot=0;r.mic=0;r.advance(500);CHECK(quiet(r.c.out) && r.c.potFiltered==0 && r.c.micRaw==0);
}
static void long_run_never_emits_audio_in_rest_or_rainbow(){
  Rig r(UINT32_MAX-20000U);r.arm();
  for(unsigned i=0;i<120000;i+=10){r.pot=(i%17000<1000)?0:500;r.mic=(i%7000<50)?615:0;r.advance(10);
    if(r.c.mode==storm_uno::REPOS)CHECK(quiet(r.c.out));
    if(r.c.mode==storm_uno::ARC_EN_CIEL){CHECK(!r.c.out.soundHz);distinct(r.c.out);}
    CHECK(r.c.out.soundHz<=1090);
  }
}
int main(){
  struct Test{const char *name;void(*run)();};
  const Test tests[]={
    {"boot requires ground",boot_requires_knob_ground},{"serial stop latch",stop_is_latched_until_ground_return},
    {"minimum stops every state",minimum_stops_rainbow_and_storm_on_next_sample},{"OFF hysteresis",knob_hysteresis_does_not_chatter_at_off_boundary},
    {"eight distinct rainbow colors",rainbow_has_eight_simultaneously_distinct_colors},{"moving rainbow without auto storm",rainbow_moves_without_any_automatic_storm},
    {"knob palette and speed",knob_changes_palette_and_animation_speed},{"mic pulse thresholds",microphone_hysteresis_does_not_filter_a_short_pulse},
    {"50ms pulse yields one3s storm",pulse50ms_causes_one_storm_then_returns_at3seconds},{"three bounded glows and tones",storm_has_three_bounded_glows_and_audio_bursts},
    {"pot does not interrupt storm",pot_motion_during_storm_does_not_select_early_return},{"busy clap never queues",busy_clap_is_consumed_and_never_queued},
    {"held HIGH needs LOW",held_high_never_restarts_without_new_low},{"rest pulse never replays",pulse_in_rest_is_not_replayed_when_knob_turns_on},
    {"minimum beats simultaneous clap",minimum_wins_over_a_simultaneous_new_clap},{"rollover storm and stop",storm_duration_and_stop_survive_millis_rollover},
    {"ADC clamp",adc_inputs_clamp_and_rest_stays_quiet},{"long run bounds",long_run_never_emits_audio_in_rest_or_rainbow}
  };
  unsigned failures=0;for(const auto &t:tests){try{t.run();printf("PASS %s\n",t.name);}catch(const char *e){++failures;fprintf(stderr,"FAIL %s: %s\n",t.name,e);}}
  printf("%zu host properties, %u failures. No hardware accessed.\n",sizeof(tests)/sizeof(tests[0]),failures);return failures?1:0;
}
