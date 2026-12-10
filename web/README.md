# VIS147A private technical portal

A separate English technical dossier for Thamagicube. It does not replace or modify the historical website. The only application route is `/vis147a`, with its own protected subroutes.

The interface uses a title/revision block, ruled project and evidence tables, and a large same-origin Velxio editor. It distinguishes real recordings, extracted stills, actual UI captures, explicit sensor proxies and physical-only reference diagrams. No new personal reflection is supplied.

## Access boundary

Server authorization is checked before returning the page, catalog, project source, firmware, simulator JavaScript/WASM, fonts or private media. A signed HttpOnly, SameSite=Strict cookie is scoped to `/vis147a`; production cookies are Secure. Login and all POST requests require the same Origin. Unconfigured authentication fails closed with HTTP503.

Set `VIS147A_PASSWORD_HASH` to a scrypt hash, and `VIS147A_SESSION_SECRET` to a separately generated random secret of at least 32 characters. Neither belongs in source control. `node scripts/hash-password.mjs` reads a password from stdin and emits only its salted hash. Do not put a real password in a shell command argument or commit it. Rotate the session secret to revoke existing sessions; sign-out clears the current browser cookie.

All responses use `private,no-store`. Files are read only from the configured private data root after a realpath containment check. Directory traversal and symlink escape are blocked. Hardware upload/cloud-sharing endpoints are not exposed; browser serial/USB/HID/camera/microphone permissions are disabled. These controls are covered by server tests. They are not a claim that a production deployment has been audited.

## Private data stays outside the public Git repository

`VIS147A_DATA_ROOT` points to the assembled private dossier. `VIS147A_RUNTIME_DATA` points to another private directory outside this repository. Run:

```sh
node scripts/prepare-data.mjs
```

with both variables set. This writes a private catalog and a firmware index. It does not copy media into the public source project. Do not commit dossier files, Canvas receipts/briefs, course archives, contacts, image metadata, credentials or this generated catalog. `.gitignore` excludes caches, built runtime, local environment files and private-data directories. The public repository should contain the integration source and selected cleaned technical projects only.

## Velxio integration

Upstream: https://github.com/davidmonterocrespo24/velxio
Pinned source commit used locally: `e19a166cd6d3a80f74857dc319a454f0b35e5804`.
License: AGPL-3.0; preserved in `VELXIO-LICENSE.txt`. Space Mono font license is in `app/fonts/OFL.txt`.

Install the frontend dependencies in that upstream checkout, set `VELXIO_SOURCE_ROOT` to it, and run:

```sh
node scripts/build-velxio.mjs
```

The script builds actual Velxio frontend code into the ignored `vendor/velxio-dist`. It applies the integration at build time: route basename, protected same-origin assets, official VLX import and official prebuilt-firmware seam. It does not modify the upstream checkout. The local RGB normalization patch is preserved under `patches/`; apply it to the pinned upstream source to reproduce the observed colour fix. Local `storm-within` and `hw-rendus` development directories are removed from the built runtime so private projects are loaded only through the protected file route.

Corresponding integration source is this repository, the pinned upstream source and `patches/upstream-local-rgb.patch`. Preserve this source offer and the upstream license when redistributing the modified runtime. Coursework content is separate from the simulator program.

The browser iframe uses `/vis147a/simulator/`, not an external/local-development URL. It imports a chosen protected `.vlx` through Velxio's actual `importVlxFile` function. Opening a project does not automatically Run it.

## Supported execution

The prepared catalog contains 14 projects: ten homework simulations, two homework physical references, the cloud's Uno simulation and the cloud's Uno/C3 physical reference. Eleven exact-source Uno firmware files are available. When filenames, contents and board match a prepared fingerprint, the server returns the existing integrity-checked HEX. Editing the sketch does not silently reuse a stale binary.

An edited sketch needs a separate compilation service configured in `VELXIO_BACKEND_URL`; the browser calls only the protected same-origin proxy. Optional backend credentials remain server environment values. Only Uno browser compilation is forwarded. Without a backend, edited-source compilation returns an explicit limitation. C3/S3/QEMU, I2S acoustics and hardware uploads are not supported. Physical-reference projects return a Do not Run error instead of an Uno substitute.

The light input in HW2-3 is an explicit ADC proxy; the DHT22 in HW3-2 is an explicit simulation adapter. Actual LDR/DHT11 wiring has separate non-simulated diagrams. The cloud's A0 microphone pulse is an explicit `0 → 615 → 0` proxy. No physical sound or camera inference is claimed.

## Local run and verification

Use Node 22 or later. With authentication and private paths configured, run:

```sh
node --test test/*.test.mjs
node server/local.mjs
```

The listener binds only to `127.0.0.1:8787` by default. Open `/vis147a`, sign in, select a project, and explicitly open the editor. Select Run only for a supported Uno simulation. Tests exercise authentication of all asset classes, same-origin POSTs, cookie integrity, traversal, firmware/source integrity, reference/unsupported-board rejection and upload-route denial. DOM contract checks were also performed on the interface. A full integrated browser Run has not yet been observed for this new build; do not confuse API/build checks with that observation.

## Deployment status and limits

**Not deployed. No production source or route has been edited.** The historical production application is maintained separately. Its source must be accessed through an authorized session and reviewed before an additive route is prepared. An older static-export repository is not established as production source.

`api/entry.mjs` and `vercel.json` prepare an isolated serverless entry. Any production integration must add only an authenticated `/vis147a` route/rewrite after reviewing the real production source. The generated simulator runtime and private dossier cannot be fetched from the public Git repository. A production deployment needs an explicitly supplied private artifact or private object-storage adapter; a local filesystem path does not exist on a Vercel function. Large video delivery and function bundle limits must be addressed before deployment. Do not place private assets in a Vercel `public/` directory or use unauthenticated blob URLs.

The private runtime includes Monaco/WASM assets and is roughly 98 MiB; exact build size is recorded by local QA. Vercel packaging, resource limits, route preservation and the deployed asset authorization boundary still need a deployment-specific review and test. No password prompt in client JavaScript, hidden URL, `noindex` flag or public Git repository supplies privacy by itself.
