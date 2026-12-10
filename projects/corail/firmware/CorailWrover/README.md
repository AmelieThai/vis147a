# CORAIL — WROVER, version à états marqués

16 coraux, 3 LED chacun, soit 48 pixels dans l’ordre C01 → C16. Cette version réunit caméra, LED, trois potentiomètres B10K, deux servos SG90, HC-SR04, LDR, buzzer et OLED. Le programme de vision TinyGestureSSD reste exécuté localement sur la Freenove S3 3.0.2 ; la WROVER reçoit PALM/FIST/NONE par UART.

Le branchement qui avait fait chauffer un potentiomètre est annoncé corrigé par l’utilisateur. L’incident et les essais précédents restent conservés dans les rapports datés. L’utilisateur a accepté les réactions complètes et confirmé l’absence d’échauffement après correction à luminosité20/255. Le nouveau plafond255/255 a ensuite été observé en DEMO : les16blocs sont déclarés plus lumineux et stables. Le programme complet est maintenant actif en INTERACTIF ; la charge prolongée à255 reste à vérifier.

## Réactions plus marquées

| Entrée | Réaction |
|---|---|
| Caméra : aucune pose reconnue, résultat faible ou expiré | Arc-en-ciel plus vif et plus rapide sur les dix coraux IA |
| Paume ouverte | Bleu pur, une variation d’intensité de 500 ms à l’entrée, puis bleu fixe |
| Poing fermé | Rouge pur, même accent unique de 500 ms, puis rouge fixe |
| Distance strictement inférieure à 40 cm | Consignes servo1 = 135 et servo2 = 45 ; C11 rose |
| Distance strictement supérieure à 60 cm | Consignes 90/90 au centre ; C11 vert |
| Distance entre 40 et 60 cm, bornes comprises | Conserve l’état précédent, pour éviter les oscillations |
| Pas d’écho valide pendant 500 ms | Cible au centre ; les servos suivent la rampe |
| Potentiomètre C02 / GPIO34 | C04 : noir au minimum, puis orange d’intensité 1–255 |
| Potentiomètre C09 / GPIO35 | Hauteur du son 150–2 000 Hz ; ADC 0–100 = silence |
| Potentiomètre C15 / VP36 | C15 : toutes les teintes, saturation et niveau à 255 |
| LDR / VN39 | C06 bleu sous ADC1365, ambre entre1365 et2729, blanc à partir de2730 ; nombre N aléatoire conservé |

La luminosité globale passe à **255/255**, au maximum demandé. Les variations des animations et des potentiomètres restent actives. L’utilisateur déclare une alimentation5V de3A ou plus ; son courant réel et l’autonomie ne sont pas mesurés. Aucun changement de GPIO, de limite mécanique ou d’impulsion servo : consignes **45–135**, centre90, impulsions1000–2000µs et rampe bornée à6° par mise à jour de20ms. La distance est lue toutes les100ms. Le centrage initial dure une seconde. Les angles et la vitesse physiques ne sont pas calibrés ; l’OLED peut ralentir ponctuellement la boucle.

Les dix coraux IA sont C01,C03,C05,C07,C08,C10,C12,C13,C14,C16. Les six rôles locaux C02,C04,C06,C09,C11,C15 restent indépendants. Les trames répétées d’une même pose ne relancent pas l’accent lumineux. Aucun effet blanc clignotant n’est ajouté.

## Démarrage et commande

La carte démarre en **REPOS**, LED éteintes, servos détachés, son coupé. Deux appuis courts sur BOOT après démarrage conduisent à **INTERACTIF** : REPOS → DEMO LED → INTERACTIF. Un appui long de1,2s ramène à REPOS. EN/RESET redémarre la carte. Aucun encodeur n’est requis.

Entrer explicitement en INTERACTIF arme les deux servos et le son. Mettre le potentiomètre C09 au minimum avant l’entrée. Les commandes SERVO OFF et SON OFF restent effectives jusqu’à une nouvelle entrée en INTERACTIF ou une commande ON. Les trames caméra ne réarment aucune sortie.

L’OLED conserve quatre grandes lignes en taille2 : MODE, D, IA et N. `OLED POTS` affiche les valeurs brutes34/35/VP ; `OLED NORMAL` rétablit la page habituelle. La page normale revient au redémarrage.

## Câblage conservé

WROVER : caméra débranchée hors tension, microSD retirée. Ruban GPIO18 →330Ω →DIN de C01 ; servos13/14 ; potentiomètres34/35/VP36 ; LDR VN39 ; HC-SR04 TRIG27/ECHO26 après diviseur1kΩ/2kΩ ; piezo25 via100Ω ; OLED SDA21/SCL22. Les potentiomètres et la LDR sont alimentés en3,3V.

S3 TX GPIO1 →WROVER RX19 ; WROVER TX23 →S3 RX GPIO14 ; GND commun,115200bauds. GPIO1 de la S3 désigne la broche numérotée, pas sa console USB. Caméra S3 branchée.

Chaque carte est alimentée par USB. Le ruban et les servos prennent leur5V sur la source extérieure ; tous les GND sont communs. Le+5V extérieur n’est pas relié au5V des cartes déjà sur USB. Voir le [guide fil par fil](<../../SANS ACHAT - montage actuel.md>).

## Commandes USB

115200bauds, fin de ligne Nouvelle ligne :

- STATUS, STOP, REPOS, DEMO, INTERACTIF, TEST.
- SERVO1=45..135, SERVO2=45..135, SERVO ON/OFF, SON ON/OFF.
- POTS ON/OFF, LDR ON/OFF, DIST ON/OFF, OLED ON/OFF, OLED POTS/NORMAL.
- BOUTON ON/OFF, UART ON/OFF, PIXEL=0..47,R,G,B, LEDS/OFF.

`IA=PALM,900`, `IA=FIST,900`, `IA=NONE,0` sont des simulations USB identifiées. Elles entrent en INTERACTIF et peuvent donc armer les sorties. Elles ne servent pas de preuve de reconnaissance réelle. Le vrai protocole caméra est `G,PALM|FIST|NONE,score0..1000`, seuil600, expiration2s. Les anciens tags FAST/SLOW/FIVE/TWO/LIKE sont rejetés.

## Validation et programmes

Compilation Arduino ESP32 core3.3.10, carte `esp32:esp32:esp32wrover`. Programme392519octets, RAM25260octets. Tests logiques et runtime simulé PASS : seuils exacts40/60, hystérésis, grâce500ms, absence/invalidité et débordement de millis, rampe et limites, centrage, arrêt persistant, accent unique malgré UART répété, cartographie48 et indépendance10IA/6locaux. Audit indépendant : aucun bug bloquant.

```sh
clang++ -std=c++17 -Wall -Wextra -Werror tests/test_logic.cpp -o /tmp/corail_logic
/tmp/corail_logic
clang++ -std=c++17 -Wall -Wextra -Werror -Itests/stubs tests/test_runtime.cpp -o /tmp/corail_runtime
/tmp/corail_runtime
```

Application WROVER :392672octets, SHA256 `f3c7c2a868fe4b0546f46f4530eb0e156f2092d64a1129fa0ba57a38a9aa410f`. S3 inchangée :1946608octets, SHA256 `61b9742eec91ff4e3545d6ed6697157ce1a0308de3c6555c70318010d12d4126`.

Les trois réactions caméra, les lectures ADC et le mouvement plus vif des deux servos avaient été confirmés avant cette révision. La correction du potentiomètre et l’absence d’échauffement à20/255 ont été confirmées par l’utilisateur pendant son essai. Les réactions globales lui conviennent ; il n’y a pas eu de nouveaux balayages isolés des trois potentiomètres dans les journaux. L’observation des16blocs en DEMO255 est confirmée : plus lumineux et stables. INTERACTIF complet est ensuite rétabli ; charge/thermique prolongées à255 restent non testées. Supports, fonctionnement sous charge, autonomie et photos/vidéo finales restent à terminer. Voir [le rapport de cette version](<../../../Essais materiels/2026-12-02 etats marques/Validation - etats marques.json>) et les rapports historiques conservés.

Pour réinstaller : SOIT quatre images séparées, SOIT l’image merged seule, jamais les deux. Empreintes et offsets dans firmware/manifest.json.

Alimentation : l’estimation fabricant de60mA par pixel en blanc maximal donne2,88A pour48pixels, hors servos. C’est une référence maximale, pas une mesure du montage ni un mode blanc intégral ajouté au programme. [Référence Adafruit](https://learn.adafruit.com/adafruit-neopixel-uberguide/powering-neopixels/).

État courant : INTERACTIF complet à255/255, tous les modules actifs. OLED0x3C réactivé par OLED ON après un premier scan manqué ; page NORMAL active.
