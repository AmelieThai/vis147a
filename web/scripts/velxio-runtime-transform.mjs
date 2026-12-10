// Build-time changes to the pinned upstream source. The source checkout is
// never rewritten. Fail loudly if an upstream seam changes.
function replaceOnce(code, from, to, label) {
  if (code.split(from).length !== 2) throw new Error('Pinned Velxio runtime seam changed: ' + label);
  return code.replace(from, to);
}

export function patchProtectedAssetPaths(code,base='/vis147a/simulator/') {
  return code.replace(/(['"`])\/(wasm|bus-chips|components|monaco|examples-thumbs|boards)\//g,`$1${base}$2/`)
    .replace(/(['"])\/components-metadata\.json/g,`$1${base}components-metadata.json`);
}

export function patchNgspiceClient(code) {
  return replaceOnce(code,
    "    this.initPromise = this.request('init', { config: { assetBaseUrl: this.assetBaseUrl } }, 'ready')\n      .then(() => undefined);",
    `    this.initPromise = new Promise<void>((resolve, reject) => {
      const deadline = setTimeout(() => {
        reject(new Error('Circuit engine initialization timed out (45s). Reload the editor and try again.'));
        this.dispose();
      }, 45_000);
      this.request('init', { config: { assetBaseUrl: this.assetBaseUrl } }, 'ready')
        .then(() => { clearTimeout(deadline); resolve(); }, error => {
          clearTimeout(deadline); reject(error); this.dispose();
        });
    });`, 'client initialization');
}

export function patchNgspiceWorker(code) {
  code = replaceOnce(code,
    '\t\tmoduleReady = new Promise((resolve, reject) => {\n\t\t\tself.Module = {',
    `\t\tmoduleReady = new Promise((resolve, reject) => {
\t\t\tconst deadline = setTimeout(() => reject(new Error('ngspice WASM initialization timed out (30s).')), 30_000);
\t\t\tconst fail = error => { clearTimeout(deadline); reject(error instanceof Error ? error : new Error(String(error))); };
\t\t\tself.Module = {
\t\t\t\tonAbort: reason => fail(new Error('ngspice WASM initialization aborted: ' + String(reason))),`, 'worker initialization');
  code = replaceOnce(code,
    '\t\t\t\tonRuntimeInitialized: () => {\n\t\t\t\t\tbindApi();\n\t\t\t\t\tresolve();\n\t\t\t\t},',
    `\t\t\t\tonRuntimeInitialized: () => {
\t\t\t\t\ttry { bindApi(); clearTimeout(deadline); resolve(); } catch (error) { fail(error); }
\t\t\t\t},`, 'WASM readiness');
  code = replaceOnce(code,
    '\t\t\t} catch (error) {\n\t\t\t\treject(error);\n\t\t\t}',
    '\t\t\t} catch (error) {\n\t\t\t\tfail(error);\n\t\t\t}', 'glue loading failure');
  code = code.replaceAll(
    'fetch(resolveAssetUrl(moduleConfig.assetBaseUrl, fileName))',
    'fetch(resolveAssetUrl(moduleConfig.assetBaseUrl, fileName), { signal: AbortSignal.timeout(30_000) })');
  return replaceOnce(code,
    "\tconst spinitText = await fetchText('spinit');",
    "\tconst spinitText = await fetchText('spinit');\n\tif (/^\\s*</.test(spinitText)) throw new Error('ngspice spinit returned HTML instead of its initialization script.');", 'initialization asset validation');
}
