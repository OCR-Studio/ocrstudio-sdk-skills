# Node.js / TypeScript (Windows, macOS)

Addon: `bin/nodeocrstudiosdk.node` (N-API, so not tied to one Node version; the minimum Node version is in
the Node sample's `README.txt`).

```js
const sdk = require(process.env.OCRSTUDIO_NODE_ADDON);   // absolute path to nodeocrstudiosdk.node
sdk.OCRStudioSDKInstance.LibraryVersion();
const instance = sdk.OCRStudioSDKInstance.CreateFromPath(configPath, JSON.stringify({
  enable_lazy_initialization: false, enable_delayed_initialization: false }));
const session = instance.CreateSession(signature, JSON.stringify(params));
// Session activation (most deliveries) - enable and implement requestActivation() (inside an async function):
// if (session.IsLocked()) {
//   session.Unlock(await requestActivation(session.UnlockRequest().CStr()));   // customer backend -> activation server
// }
const image = sdk.OCRStudioSDKImage.CreateFromFile(path);
session.ProcessImage(image);
const result = session.CurrentResult();
const json = JSON.parse(result.Serialize().CStr());       // OCRStudioSDKString → .CStr()
```
Method names mirror C++ (`TargetsCount`, `TargetByIndex`, `ItemsBegin/ItemsEnd`, `IsEqualTo`, `Step`, `Item`, `Name`,
`Description`, `Image`, `ExportBase64JPEG().CStr()`, `Reset`). The samples do not show how native objects are released
(no `delete()` calls) nor whether byte buffers (`Buffer`) are accepted by `CreateFromFileBuffer` or a delegate can be passed:
inspect the addon (`Object.getOwnPropertyNames(sdk.OCRStudioSDKImage)`) and ask OCR Studio before relying on them.
Until confirmed, pass uploads as files (`CreateFromFile`) or base64 (`CreateFromBase64FileBuffer`).

## Session activation

Most deliveries require session activation: right after `CreateSession`, if the session is locked, send `UnlockRequest()`
to the activation server through the customer's backend and pass the reply to `Unlock()` (`session-workflows.md` §10).
The addon exposes `IsLocked()`, `UnlockRequest()` and `Unlock()`. Do the HTTP call before the synchronous processing, in
the same worker process that owns the session.

## Service design

All calls are **synchronous** and block the event loop - the sample Express server does this, which is only acceptable
for demos. For production:
- Run recognition in separate worker processes (e.g. a small pool via `child_process.fork`, `piscina` with
  `worker_threads` only after confirming the addon is worker-safe, or a job queue such as BullMQ).
- Each worker process: one instance created at startup, one session per job, `session.Reset()`/drop it after converting.
- Uploads (`multer`): enforce size/type limits and delete the temp file in `finally` (the sample never deletes `uploads/`).
- Do not print `ExportBase64JPEG()` output or full results to logs.

TypeScript: write a `.d.ts` for the subset you use (`OCRStudioSDKInstance`, `OCRStudioSDKSession`, `OCRStudioSDKImage`,
`OCRStudioSDKResult`, `OCRStudioSDKTarget`, `OCRStudioSDKItem`, `OCRStudioSDKItemIterator`, `OCRStudioSDKString`).

Smoke test: `examples/node/smoke_test.js`.
