#include "hand_speed.hpp"
#include <cstdlib>
#include <iostream>
#include <limits>

namespace {
unsigned checks = 0;
void check(bool condition, const char *message)
{
    ++checks;
    if (!condition) {
        std::cerr << "ECHEC: " << message << '\n';
        std::exit(1);
    }
}
bool near(float actual, float expected, float tolerance = 0.0001f)
{
    return std::abs(actual - expected) < tolerance;
}
corail::HandObservation hand(float cx, float cy, int64_t at, int w = 320, int h = 240)
{
    return {1, 0.847f, (cx - 0.05f) * w, (cy - 0.05f) * h,
            (cx + 0.05f) * w, (cy + 0.05f) * h, w, h, at};
}
corail::SpeedResult observe(corail::HandSpeedTracker &tracker, const corail::HandObservation &h)
{
    return tracker.update(h, h.captured_at_us + 10000);
}

void units_and_timing()
{
    corail::HandSpeedTracker small, large, slower;
    check(observe(small, hand(.2f, .2f, 1000000)).motion == corail::Motion::NONE,
          "premiere image neutre, vitesse inconnue");
    observe(large, hand(.2f, .2f, 1000000, 640, 480));
    observe(slower, hand(.2f, .2f, 1000000));
    const auto a = observe(small, hand(.3f, .2f, 1250000));
    const auto b = observe(large, hand(.3f, .2f, 1250000, 640, 480));
    const auto c = observe(slower, hand(.3f, .2f, 1500000));
    check(a.has_velocity && near(a.raw_speed, .4f), "0.1 largeur en 0.25 s = 0.4/s");
    check(near(a.raw_speed, b.raw_speed), "meme mouvement relatif a deux resolutions");
    check(near(c.raw_speed, .2f), "temps double donne vitesse divisee par deux");
    check(a.score == 847, "score UART conserve confiance de detection");

    corail::HandSpeedTracker diagonal, delayed;
    observe(diagonal, hand(.2f, .2f, 1000000));
    check(near(observe(diagonal, hand(.3f, .3f, 1250000)).raw_speed, .5656854f),
          "axes normalises separes et distance 2D");
    delayed.update(hand(.2f, .2f, 1000000), 1100000);
    check(near(delayed.update(hand(.4f, .2f, 1250000), 1700000).raw_speed, .8f),
          "vitesse datee acquisition malgre temps de calcul variable");

    corail::HandSpeedTracker still;
    observe(still, hand(.2f, .2f, 1000000));
    const auto stationary = observe(still, hand(.2f, .2f, 1250000));
    check(stationary.motion == corail::Motion::SLOW && near(stationary.raw_speed, 0),
          "main immobile est SLOW apres deux observations");
}

void smoothing_and_hysteresis()
{
    corail::HandSpeedTracker ema;
    observe(ema, hand(.2f, .2f, 1000000));
    check(observe(ema, hand(.4f, .2f, 1250000)).motion == corail::Motion::FAST,
          "mouvement rapide initialise FAST");
    const auto one_stop = observe(ema, hand(.4f, .2f, 1500000));
    check(one_stop.filtered_speed > .34f && one_stop.filtered_speed < .35f &&
          one_stop.motion == corail::Motion::FAST,
          "EMA amortit arret bref et hysteresis conserve FAST dans la bande");
    check(observe(ema, hand(.4f, .2f, 1750000)).motion == corail::Motion::SLOW,
          "arret maintenu franchit seuil bas vers SLOW");

    corail::SpeedConfig quick;
    quick.smoothing_tau_s = .001f;
    corail::HandSpeedTracker from_fast(quick), from_slow(quick);
    observe(from_fast, hand(.2f, .2f, 1000000));
    observe(from_fast, hand(.4f, .2f, 1250000));
    check(observe(from_fast, hand(.475f, .2f, 1500000)).motion == corail::Motion::FAST,
          "0.3/s conserve FAST lorsque venant de FAST");
    check(observe(from_fast, hand(.5f, .2f, 1750000)).motion == corail::Motion::SLOW,
          "0.1/s passe sous seuil de retour SLOW");
    observe(from_slow, hand(.2f, .2f, 1000000));
    check(observe(from_slow, hand(.275f, .2f, 1250000)).motion == corail::Motion::SLOW,
          "0.3/s reste SLOW lorsque venant de SLOW");
    check(observe(from_slow, hand(.425f, .2f, 1500000)).motion == corail::Motion::FAST,
          "0.6/s franchit seuil haut vers FAST");
}

void loss_resets()
{
    // Chaque cas part d'un FAST actif. La reacquisition est volontairement
    // loin : sans abandon d'ancre, elle produirait un faux mouvement rapide.
    for (int kind = 0; kind < 10; ++kind) {
        corail::HandSpeedTracker tracker;
        observe(tracker, hand(.2f, .2f, 1000000));
        observe(tracker, hand(.4f, .2f, 1250000));
        auto invalid = hand(.5f, .2f, 1500000);
        int64_t now = 1510000;
        switch (kind) {
        case 0: invalid.hand_count = 0; break;
        case 1: invalid.hand_count = 2; break;
        case 2: invalid.confidence = .59f; break;
        case 3: invalid.confidence = std::numeric_limits<float>::quiet_NaN(); break;
        case 4: invalid.x2 = invalid.x1; break;
        case 5: invalid.x1 = -1; break;
        case 6: invalid.height = 0; break;
        case 7: now = 2500001; break; // Image de plus d'une seconde.
        case 8: now = 1499999; break; // Date future.
        case 9: invalid.captured_at_us = 0; break;
        }
        check(tracker.update(invalid, now).motion == corail::Motion::NONE,
              "observation invalide ou ambigue neutralise");
        check(observe(tracker, hand(.85f, .2f, 2750000)).motion == corail::Motion::NONE,
              "reacquisition lointaine reancre sans faux FAST");
        check(observe(tracker, hand(.85f, .2f, 3000000)).motion == corail::Motion::SLOW,
              "reacquisition immobile retrouve SLOW");
    }
}

void gaps_and_configuration()
{
    corail::HandSpeedTracker gap;
    observe(gap, hand(.2f, .2f, 1000000));
    check(observe(gap, hand(.8f, .2f, 1800000)).motion == corail::Motion::NONE,
          "intervalle de 0.8 s abandonne ancienne ancre");
    check(observe(gap, hand(.8f, .2f, 2050000)).motion == corail::Motion::SLOW,
          "nouvelle ancre apres grand intervalle");
    check(observe(gap, hand(.2f, .2f, 2050000)).motion == corail::Motion::NONE,
          "date dupliquee ne divise pas par zero");
    check(observe(gap, hand(.5f, .2f, 2040000)).motion == corail::Motion::NONE,
          "date retrograde ne produit pas FAST");
    check(observe(gap, hand(.8f, .2f, 2045000)).motion == corail::Motion::NONE,
          "intervalle de 5 ms trop bref pour une mesure stable");

    corail::SpeedConfig invalid;
    invalid.fast_exit = invalid.fast_enter;
    corail::HandSpeedTracker bad(invalid);
    observe(bad, hand(.2f, .2f, 1000000));
    check(observe(bad, hand(.8f, .2f, 1250000)).motion == corail::Motion::NONE,
          "seuils mal configures restent neutres");
}
} // namespace

int main()
{
    units_and_timing();
    smoothing_and_hysteresis();
    loss_resets();
    gaps_and_configuration();
    std::cout << checks << " controles reussis : normalisation, temps, SLOW/FAST, lissage, hystereses, pertes.\n";
}
