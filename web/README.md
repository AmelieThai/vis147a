# VIS147A private technical portal

A separate English technical dossier for Thamagicube. It does not replace or modify the historical website. The only application route is `/vis147a`, with its own protected subroutes.

The interface opens as a reading portfolio: actual English assignment text, large photographs and recordings, original documents, and grouped code and fabrication downloads. The default view is the portfolio overview. Space Mono headings and an 18px sans-serif body support reading on desktop and compact screens. The same-origin Velxio simulator is a secondary tool, collapsed until explicitly opened. Captions distinguish physical records, CAD studies, simulations and written project responses.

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

`scripts/prepare-reading-content.mjs` reads the private English index, technical guides, existing PDFs and Markdown drafts into that private catalog. The public app contains rendering logic only; personal-response text is never embedded in public source. It reconstructs a strict DOM allowlist before displaying document HTML. Source documentation is kept separate from the clean submission text and media. The original Homework 1 scan is displayed directly, without inferred OCR answers. `VIS147A_READER_CONTENT_ROOT` optionally points to a private directory containing source-checked `homework-reader-notes.json` and `exploratory-reader-content.json`; the dossier remains the fallback source. PDF extraction uses `pdftotext` from PATH, `VIS147A_PDFTOTEXT`, or the installed Codex runtime when available.

## Velxio integration

Upstream: https://github.com/davidmonterocrespo24/velxio
Pinned source commit used locally: `e19a166cd6d3a80f74857dc319a454f0b35e5804`.
License: AGPL-3.0; preserved in `VELXIO-LICENSE.txt`. Space Mono font license is in `app/fonts/OFL.txt`.

Install the frontend dependencies in that upstream checkout, set `VELXIO_SOURCE_ROOT` to it, and run:

```sh
node scripts/build-velxio.mjs
```

The script checks the pinned commit and builds actual Velxio frontend code into the ignored `vendor/velxio-dist`. It applies the integration at build time: route basename, protected same-origin assets, official VLX import and official prebuilt-firmware seam. It does not modify the upstream checkout. The local RGB normalization patch is preserved under `patches/`; apply it to the pinned upstream source to reproduce the observed colour fix. Local `storm-within` and `hw-rendus` development directories are removed from the built runtime so private projects are loaded only through the protected file route.

Both runtimes resolve actual simulator files before falling back to the editor shell, and only the simulator root and `/editor` use that fallback. The extensionless ngspice `spinit` must remain its real initialization script. `scripts/velxio-runtime-transform.mjs` bounds WASM initialization to 30 seconds, reports aborts and invalid HTML responses, bounds asset fetches, and terminates an unresponsive initialization worker after 45 seconds. These changes are applied to the bundled program without rewriting upstream source.

Corresponding integration source is this repository, the pinned upstream source and `patches/upstream-local-rgb.patch`. Preserve this source offer and the upstream license when redistributing the modified runtime. Coursework content is separate from the simulator program.

The browser iframe uses `/vis147a/simulator/`, not an external/local-development URL. It imports a chosen protected `.vlx` through Velxio's actual `importVlxFile` function. Opening a project does not automatically Run it.

## Supported execution

The generated catalog distinguishes supported homework and cloud simulations from physical wiring references. When filenames, contents and board match a prepared fingerprint, the server returns the existing integrity-checked HEX. Editing the sketch does not silently reuse a stale binary. Exact counts belong to the prepared private catalog and verification report.

An edited sketch needs a separate compilation service configured in `VELXIO_BACKEND_URL`; the browser calls only the protected same-origin proxy. Optional backend credentials remain server environment values. Only Uno browser compilation is forwarded. Without a backend, edited-source compilation returns an explicit limitation. C3/S3/QEMU, I2S acoustics and hardware uploads are not supported. Physical-reference projects return a Do not Run error instead of an Uno substitute.

The light input in HW2-3 is an explicit ADC proxy; the DHT22 in HW3-2 is an explicit simulation adapter. Actual LDR/DHT11 wiring has separate non-simulated diagrams. The cloud's A0 microphone pulse is an explicit `0 → 615 → 0` proxy. No physical sound or camera inference is claimed.

## Local run and verification

Use Node 22 or later. With authentication and private paths configured, run:

```sh
node --test test/*.test.mjs
node server/local.mjs
```

The listener binds only to `127.0.0.1:8787` by default. Open `/vis147a`, sign in, select a project, and explicitly open the editor. Select Run only for a supported Uno simulation. Tests exercise authentication of all asset classes, same-origin POSTs, cookie integrity, traversal, firmware/source integrity, reference/unsupported-board rejection and upload-route denial. DOM contract checks were also performed on the interface. An actual integrated browser Run of HW2-1A was observed: exact-source firmware succeeded, Stop became available and the live editor showed the Uno with a lit red LED and unlit green LED. Other project runs remain separate checks.

## Deployment status and limits

**Production publication is a separate action.** The prepared Cloudflare target is the independent hostname `vis147a.thamagicube.com`, serving the authenticated application under `/vis147a`. This does not require editing or replacing the historical `thamagicube.com` application. The public Git repository supplies source, not the private dossier or built private deployment assets.

`wrangler.jsonc` configures an Assets binding with `run_worker_first: true` on every path and disables automatic HTML and missing-file handling. Authentication runs before every `ASSETS.fetch`, including requests aimed at internal chunk URLs. The Worker never forwards arbitrary paths to Assets. These settings follow Cloudflare's [binding and authentication routing documentation](https://developers.cloudflare.com/workers/static-assets/binding/) and [HTML handling documentation](https://developers.cloudflare.com/workers/static-assets/routing/advanced/html-handling/).

After the dossier files and runtime catalog are frozen, set the two private input paths and run `npm run prepare:worker`. The current submission site serves the canonical portfolio PDF and individual project files; the complete ZIP is a separately verified local deliverable and is not advertised or staged on the website. The optional `VIS147A_PRIVATE_ZIP` adapter remains available for other operator configurations, but is unset for this snapshot. The preparation script copies data only into ignored `.private-worker-assets`, replaces absolute firmware paths with safe relative keys, verifies firmware checksums, and splits files into deduplicated chunks of at most 8 MiB. Its manifest and staging report are private and must never be committed. It rejects symlinks and files that change during preparation.

A macOS metadata-only `ctime` transition is accepted only after a second bounded read of the same open file confirms an identical SHA256 and settled post-read stats. Size, modification-time, identity, truncation and content changes still fail closed; these paths have focused regression tests.

The pinned build records its upstream public asset inventory. Preparation can omit an unreferenced numeric conflict copy only inside the derived simulator output, when a canonical counterpart exists, sizes agree, and the copy is absent from that pinned inventory. Literal, URL-encoded and CSS-escaped text references retain the copy. An optional bounded child supplies SHA identity evidence; readable distinct copies are retained. Canonical runtime files and dossier files are unaffected, and no source files are deleted. `node worker/prepare-assets.mjs --check-vendor` checks this inventory without reading the dossier or writing assets. `node scripts/build-velxio.mjs --index-assets-only` refreshes the pinned inventory for an existing build without rebuilding it. Input reads have a 30-second diagnostic limit; incomplete preparation never emits the usable manifest.

The Worker streams chunk bodies incrementally, supports single closed, open-ended and suffix byte ranges, and returns accurate `HEAD` metadata without reading file chunks. Cloudflare's `FixedLengthStream` preserves the actual response length as required by its [Response API](https://developers.cloudflare.com/workers/runtime-apis/response/). Range completion or client cancellation stops remaining reads. All application responses use private no-store headers rather than the underlying Assets cache headers. Chunking keeps every uploaded asset below Cloudflare's [25 MiB individual file limit](https://developers.cloudflare.com/workers/platform/limits/); preparation conservatively enforces the free-plan 20,000 asset limit.

The Worker requires `VIS147A_ACCESS_PASSWORD` (a generated password of at least 24 characters) and `VIS147A_SESSION_SECRET` (an independent random value of at least 32 characters) as Worker secrets. Missing secrets fail closed. Never put them in Wrangler `vars`, a public `.env`, shell command arguments, or the source manifest. Wrangler 4.59.3 is the locally validated CLI. `npm run worker:dry-run` checks the Worker bundle without deployment. Publication, secret provisioning, DNS and deployed authentication/range checks remain separate operator actions. This path uses the existing Worker/Assets account and does not require an R2, Blob or new API token.

The legacy `api/entry.mjs`, `vercel.json` and optional private Blob adapter remain available for Node/serverless compatibility. Cloudflare Worker delivery has no dependency on those adapters or a compilation backend.

Run `npm run prepare:public` after source edits to refresh the explicit source allowlist. It includes the pinned upstream source reference, license, RGB patch, runtime transform, lockfile, Worker and tests. Built assets, private metadata, environment files, credentials and local Wrangler state are excluded.
