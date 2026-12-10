# Production 3.0.2 — entrée CW90 — 2 décembre 2026

**Compilation, téléversement et démarrage réussis. Trois réactions physiques confirmées : multicolore sans main, bleu paume ouverte, rouge poing fermé.**

ESP-IDF 5.5.2 / ESP-DL 3.3.14. Application : **1 946 608 octets**, SHA-256 `61b9742eec91ff4e3545d6ed6697157ce1a0308de3c6555c70318010d12d4126`.

Partition factory 0x7e0000, environ 76 % libres ; DIRAM statique 119 903 octets, 35,08 %. Fin exclusive de l’application 0x1fb3f0 ; fin de secteur à effacer 0x1fc000. Bootloader et partitions identiques à 3.0.1. Flash 8 Mio et PSRAM OPI 8 Mio conservées.

Prétraitement : RGB565BE → RGB888 → Pillow bilinéaire 128 × 128 RGB/int8 → rotation CW90 en place → inférence. Poids, normalisation, seuil 0,60 et classes inchangés. Treize références Pillow et treize rotations NumPy de 49 152 octets chacune passent, ainsi que les 73 cas softmax, gardes de forme et tests de capture/CRC. Ces tests logiciels sont distincts de la validation physique.

Les premières versions 3.0/3.0.1 n’avaient pas produit les bonnes réactions dans ce cadrage. La correction d’orientation CW90 est la version validée. Les images et journaux SNAP bruts restent privés ; ils ne sont pas copiés dans le code, les guides ou le ZIP public.

## Programmes installés et preuve

| Carte | Application | Écriture et démarrage |
|---|---|---|
| WROVER | 392 080 octets ; SHA-256 `61b90ac809efa3cc3c330d240ff7cc8190e2934e3ad6a3a62ee645ce740fd2e1` | Quatre régions vérifiées, démarrage confirmé |
| S3 CorailS3IA 3.0.2 | 1 946 608 octets ; SHA-256 `61b9742eec91ff4e3545d6ed6697157ce1a0308de3c6555c70318010d12d4126` | Trois régions vérifiées, démarrage confirmé |

La [validation caméra du 2 décembre](<../../../Essais materiels/2026-12-02 paume-poing/Validation - paume poing.md>) conserve la réponse utilisateur et les journaux figés sans images. S3 : 61 états PALM et 41 FIST ; WROVER : 48 PALM et 31 FIST reçus de source UART S3, scores ≥ 600. Aucune simulation USB ne sert à cette validation. Inférence observée vers 163 ms. Essai avec une main, dans le cadrage et l’éclairage courants ; aucune précision statistique générale n’est revendiquée.

Les commandes des trois potentiomètres restent à résoudre : aucune réaction intensité/couleur confirmée et hauteur sonore non corrélée à la rotation. Leur alimentation 3,3 V est mesurée. Le buzzer a produit une note courte confirmée ; cela valide le buzzer, pas son potentiomètre. Les supports, le montage sous charge, l’alimentation complète, l’autonomie et les photos/vidéo finales restent à vérifier.
