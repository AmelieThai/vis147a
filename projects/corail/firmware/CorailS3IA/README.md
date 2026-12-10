**Le branchement qui faisait chauffer un potentiomètre est annoncé corrigé par l’utilisateur. La WROVER est mise à jour vers les états marqués ; le programme caméra S3 3.0.2 est inchangé. Réactions globales et absence de chauffe confirmées à20/255 ; DEMO255 ensuite déclarée plus lumineuse et stable. INTERACTIF complet est rétabli; charge prolongée à255 non validée.**

# Corail S3 IA3.0.2 — main ouverte / poing fermé

Reconnaissance locale sur Freenove ESP32-S3 WROOM CAM, avec 8 Mio de flash et 8 Mio de PSRAM OPI. Aucune inférence sur le Mac, aucun cloud, aucun flux d’images USB requis. La production **3.0.2 est téléversée**, ses trois régions et son démarrage sont vérifiés. Après correction d’orientation CW90, l’utilisateur confirme « Oui, les trois réactions fonctionnent ». `firmware/manifest.json` conserve les empreintes et la [validation caméra du 2 décembre](<../../../Essais materiels/2026-12-02 paume-poing/Validation - paume poing.md>).

La caméra GC0308 conserve ses broches, son horloge 10 MHz et ses images RGB565 QVGA 320 × 240. ESP-DL convertit explicitement RGB565BE→RGB888. Un filtre bilinéaire reproduit le contrat Pillow de l’auteur en 128 × 128 RGB, puis quantifie en INT8 NHWC avec exposant −7. Après cette quantification, une rotation de 90° horaires corrige le montage de cette carte, avant copie SNAP et inférence. La constante est dans `main/input_rotation.hpp`; aucun tampon image supplémentaire. Il n’y a ni normalisation ImageNet, ni permutation RGB/BGR, ni soustraction de 128.

Le vrai modèle TinyGestureSSD pretrained QAT1.0 reconnaît six gestes. La tête neuronale produit fond, fist, palm, like, ok, peace, point. Le softmax inclut les sept canaux. On choisit la meilleure classe parmi tous les ancrages et toutes les classes foreground **avant** de filtrer les actions du tableau.

| Résultat | UART vers la WROVER |
|---|---|
| palm, confiance ≥ 0,60 | `G,PALM,score` |
| fist, confiance ≥ 0,60 | `G,FIST,score` |
| fond, faible confiance, autre geste, image invalide ou trop ancienne | `G,NONE,0` |

Le score entier 0..1000 est une confiance relative, pas une probabilité calibrée. Le programme n’utilise aucune vitesse ni forme de boîte pour nommer un geste. Le modèle suppose **une seule main** et ne garantit pas le rejet de deux mains. Une pose mal reconnue peut rester neutre; il faut vérifier avec le cadrage et l’éclairage réels.

La tâche UART indépendante émet à 4 Hz. Tout résultat daté de plus d’une seconde est neutralisé, même pendant un calcul long; la WROVER garde aussi son délai d’expiration. Un framebuffer périmé est jeté avant chaque nouvelle capture. Le framebuffer acquis est rendu après conversion et avant inférence. RGB888 et tampon de resize sont alloués une fois en PSRAM. Cinq erreurs consécutives de capture/prétraitement arrêtent la caméra et libèrent les tampons, avec sortie NONE.

## Branchements conservés

| S3 | WROVER |
|---|---|
| GPIO1 TX UART1 | GPIO19 RX |
| GPIO14 RX UART1 | GPIO23 TX, facultatif pour ce programme |
| GND | GND |

UART1 : 115200 bauds, 8N1, logique 3,3 V. Console séparée UART0 TX43/RX44 via la prise USB-UART. Couper les alimentations avant tout changement de fil. Les réglages carte restent 8 Mio flash et OPI PSRAM 80 MHz; ne pas recopier le profil 16 Mio de la référence auteur.

## Modèle, attribution et limites

658 464 octets, SHA256 `1e7ade60dc7410f2fbb8b11d78b714640d09cd88969bfa2dca6fc829fd492619`. Poids inchangés provenant de TinyGestureSSD, auteurs Youcef Harmouni, Abdelaziz Bellili et Walid Touzout, IGEE 2026. Code de référence MIT, poids CC BY-NC-SA 4.0; toutes les notices et la provenance sont dans `third_party/tinygesturessd/`. Aucun dataset HaGRID redistribué, aucune donnée inventée ni nouvel entraînement.

Les métriques de l’auteur ne valident pas notre caméra. L’essai courant, avec une main, confirme absence de main → multicolore, paume → bleu et poing → rouge sur les dix coraux IA. Les journaux figés montrent 61 PALM (620–979) et 41 FIST (651–994) sur S3, puis 48 PALM et 31 FIST reçus par WROVER, sans simulation USB. Inférence observée vers 163 ms ; 8 Mio de PSRAM, environ 6 631 920 octets libres pendant la capture. Ce test n’est pas une mesure de précision statistique. Les tests hôtes vérifient le pré/post-traitement déterministe, distinct de cette reconnaissance physique.

## Compiler et vérifier

ESP-IDF 5.5.2 et ESP-DL 3.3.14. Le SDK est installé dans un cache persistant extérieur au projet; `CORAIL_IDF_PATH` et `CORAIL_IDF_TOOLS_PATH` permettent de choisir d’autres emplacements. Aucun de ces scripts n’ouvre de port série.

```sh
./scripts/setup_macos.sh
./scripts/build.sh
```

Tests hôtes, avec un environnement Python séparé contenant `tests/requirements.txt` :

```sh
CORAIL_TEST_PYTHON=/chemin/venv/bin/python ./scripts/test_host.sh
```

Le test compare 13 images RGB complètes (638 976 octets INT8) à Pillow/NumPy et 73 cas du décodeur à une référence NumPy indépendante, avec contrôle des SHA du modèle et des références. Voir `firmware/tests.log` et `firmware/compilation.log`.

La production vitesse 2.1 précédemment flashée est conservée dans `Fusion 360/Archives/S3 production2.1 avant paume-poing - 20261202T134314Z`, avec 758 fichiers et leurs empreintes. Ses preuves matérielles restent historiques ; la version courante 3.0.2 dispose de ses propres preuves de paume/poing. Les anciens helpers vitesse conservés au projet ne sont plus inclus par l’application ni exécutés par le script de tests courant.

## Diagnostic volontaire SNAP

Voir `SNAP.md` : export de l’entrée réelle du modèle uniquement après `SNAP\n`, aucun dump automatique. Les réglages de reconnaissance restent identiques.

## Programmes installés et preuve

| Carte | Application | Écriture et démarrage |
|---|---|---|
| WROVER | 392 672 octets ; SHA-256 `f3c7c2a868fe4b0546f46f4530eb0e156f2092d64a1129fa0ba57a38a9aa410f` | Quatre régions vérifiées, démarrage confirmé |
| S3 CorailS3IA 3.0.2 | 1 946 608 octets ; SHA-256 `61b9742eec91ff4e3545d6ed6697157ce1a0308de3c6555c70318010d12d4126` | Trois régions vérifiées, démarrage confirmé |

La [validation caméra du 2 décembre](<../../../Essais materiels/2026-12-02 paume-poing/Validation - paume poing.md>) conserve la réponse utilisateur et les journaux figés sans images. S3 : 61 états PALM et 41 FIST ; WROVER : 48 PALM et 31 FIST reçus de source UART S3, scores ≥ 600. Aucune simulation USB ne sert à cette validation. Inférence observée vers 163 ms. Essai avec une main, dans le cadrage et l’éclairage courants ; aucune précision statistique générale n’est revendiquée.

Les lectures ADC des trois B10K sont confirmées; leurs effets locaux restent à revalider : aucune réaction intensité/couleur confirmée et hauteur sonore non corrélée à la rotation. Leur alimentation 3,3 V est mesurée. Le buzzer a produit une note courte confirmée ; cela valide le buzzer, pas son potentiomètre. Les supports, le montage sous charge, l’alimentation complète, l’autonomie et les photos/vidéo finales restent à vérifier.

Les images caméra et journaux SNAP bruts restent privés. Seuls des journaux figés sans images sont liés comme preuve ; ne pas distribuer de captures/base64 dans les guides ou ZIP.
