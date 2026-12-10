# VIS147A — Engineering portfolio

Amélie Thai · Electronic Technologies for Art · Fall 2026

Public source repository for Arduino exercises, **The Storm Within** wearable cloud, **CORAIL**, five exploratory project studies, and the private VIS147A web portal. New technical overviews are in English. The visual documentation uses Thamagicube’s navy / electric-blue / Space Mono art direction with engineering tables and wiring references.

Read the password-protected [course portfolio](https://vis147a.thamagicube.com/vis147a): assignments appear as readable articles with photographs, recordings, complete written responses and project-file downloads. Velxio opens only when requested.

## Projects

| Directory | Contents |
|---|---|
| `homework/` | HW1 PDF, HW2–HW4 reference sketches and Velxio projects |
| `projects/the-storm-within/` | Uno effects, ESP32-C3 I2S microphone bridge, 9 STL types, editable SCAD and current wiring |
| `projects/corail/` | WROVER controller, ESP32-S3 local hand recognition, 16 STL types and current wiring |
| `projects/explorations/` | Explicit selection of 23 firmware/CAD source files, including 7 robot STL files, plus 5 English status overviews |
| `web/` | Authenticated VIS147A portal with a same-origin Velxio runtime; private data is stored separately |

The selected Midterm and Final contain **25 main-project STL types** (9 cloud + 16 CORAIL). The exploratory robot adds **7 STL files**, counted separately; these include single-wheel and paired-wheel layouts and are not seven distinct part designs. Repeated print quantities are specified in the fabrication notes. Numerical model checks do not prove every part has been printed or fitted.

## Exploratory project status

| Study | Evidence stage | Selected source files | Exploratory STL files |
|---|---|---:|---:|
| Flash Panic | Concept study; not selected | 2 CAD scripts | 0 |
| Light follower robot | Partial prototype; loaded steering unverified | 10 firmware/CAD/STL files | 7 |
| Chained drone | Control prototype and concept; rotation/lift unverified | 3 firmware sketches | 0 |
| Jardin IA | Preanimated concept; no live AI or electronics | 3 CAD scripts | 0 |
| IRIS | Digital prototype; physical assembly and upload pending | 5 firmware/CAD files | 0 |

Each study has a concise English overview. Pitches, self-evaluations, assistant course reviews, submission receipts, user/serial logs, class sources, large Blender files and original media are outside this exploratory allowlist. EEMENTOR reference STL are not redistributed; the Jardin overview credits their source and explains the external model requirement. A modeled scene, software check or output acknowledgement does not establish fabricated performance.

## Behavior and evidence

The cloud uses a potentiometer for eight moving rainbow colors and accepts a microphone clap to trigger a three-second storm, then resumes the rainbow. It does not use a MAX98357A amplifier. Its existing hardware test was reported successful by the maker; wearable mounting, temperature and endurance are separate checks.

CORAIL uses 16 groups of three pixels, an ESP32-S3 camera with an attributed pretrained TinyGestureSSD model, a WROVER controller, local controls, two servos, an OLED and a piezo. Palm, fist and neutral responses were confirmed in the archived hardware session under its documented conditions. No general model-accuracy or prolonged combined-load claim is made.

Velxio Uno projects have exact-source precompiled firmware. LDR/DHT proxies and static C3/S3 wiring references are explicitly labeled. A simulation is not a hardware demonstration.

The cloud images here are **AI-retouched presentation copies** requesting exposure/white-balance correction. Untouched original photographs remain in the local/private submission package and are the primary hardware evidence. Fine wiring details should be checked against those originals and the wiring specification.

## Public source / private coursework

This repository does not contain the class’s unpublished briefs, grade data, attendance records, verification codes, original HEIC metadata, private submission receipts, access credentials, or the complete private media archive. The web application protects its page, catalog, simulator assets and data routes server-side. Source visibility does not make the private portal publicly accessible.

## Build and dependencies

See `web/README.md` for the portal and pinned Velxio build. See the per-project scripts for firmware setup. ESP-DL’s large dependency tree is not vendored here; the setup script retrieves the required version. The attributed TinyGestureSSD model and its license/provenance are retained.

AI assisted code, technical documentation and layout. Existing maker observations are distinguished from simulations and numerical checks. Written responses and complete project documentation are available in the private course portfolio.

## Attribution

Velxio: [davidmonterocrespo24/velxio](https://github.com/davidmonterocrespo24/velxio), GNU AGPLv3; the integration retains the upstream license, pinned source reference, modifications and reconstruction script in `web/`.

Third-party model/dependency notices remain alongside their files. No blanket license is granted here for the original artworks, photographs or student writing; third-party components keep their own licenses.
