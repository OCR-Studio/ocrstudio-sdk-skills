# Security: signature, config, personal data

## The personalized signature

- A 256-character hex string, printed in each delivery's `doc/README.md` under "Personalized signature"
  ("Your signature: ..."). It is passed as the first argument of `CreateSession`.
- It is validated **offline** and **locked to the client's copy of the native library**. Using an incorrect signature
  makes session creation fail.
- The SDK samples ship a placeholder such as `{put_your_personalized_signature_from_doc_README.md}` or
  `INSERT_SIGNATURE_FROM_README.html`. It is there intentionally, to draw the developer's attention to the signature;
  a placeholder left in code is a common cause of "session creation fails".

OCR Studio's own rule (from the README): *do not keep the signature in any asset files, only inside code; if possible
keep it on a controlled server and load it into the application via a secure channel, so the signature and the library
are separated.*

How to apply that per platform - **ask the user which option they want** and record the decision in your summary:

| Platform | Recommended | Acceptable | Never |
|---|---|---|---|
| Server / container | Fetch at startup from the customer's secret manager (Vault, AWS/GCP/Azure secrets, K8s secret mounted as env var) | Environment variable injected by the deployment system | Committed `.env`, config files, Docker image layers, logs |
| Desktop app | Fetch from the customer's backend after the user authenticates | Constant in code, obfuscated | Settings/INI/JSON files shipped with the app |
| Android / iOS / Flutter / RN | Fetch from the customer's backend over TLS (with app attestation if available), keep in memory | Constant in native code (Kotlin/Swift/Obj-C) with obfuscation (R8/ProGuard, string splitting) | `assets/`, `res/raw`, `Info.plist`, `.env` bundled in the app, JS bundle in plain text |

Rules for the agent:
- Never print, log, echo or copy the real signature into chat output, commit messages, test fixtures or examples. Refer
  to it by its location ("the signature in `doc/README.md`").
- In generated code read it through one function (`getSignature()` / `SignatureProvider`) so the source can change
  without touching the rest of the code.
- In tests and CI, read it from a CI secret; skip recognition tests when it is absent instead of failing open.

## Session unlock keys (dynamic activation)

Most deliveries require dynamic activation of the session in addition to the static activation with the signature. If
so, the session is locked (`IsLocked()` returns true) after creation. To unlock it, call `UnlockRequest()`, retrieve the
unlock message and pass it to the activation server specified with the delivery. At least one of the samples shipped
with the SDK has an example of correct activation. If the activation is performed on OCR Studio's server, the endpoint
URL and API key are credentials too: keep them on the customer's backend; the app should call the customer's backend,
which calls the activation service.

## The .ocr config

- Contains the instance configuration. Treat it as a proprietary asset: do not upload it to public repositories,
  public buckets or public container registries. Large configs should be fetched at build/deploy time from a private
  artifact store rather than committed.
- `CreateFromBuffer` lets the app load the config from encrypted storage or a private download if the customer requires it.
- Mobile: it has to be part of the app (assets/bundle) or downloaded at runtime, depending on the target characteristics,
  app environment and architecture, and the size of the config.

## Personal data in inputs and results

Images, recognized fields, face photos, MRZ and chip data are personal data (GDPR/CCPA etc.).
- Process in memory; if images must be stored, store them encrypted with a retention limit decided by the customer.
- Do not log images, base64 blobs, full results or field values. Log metadata only: document type, timing, accepted flags,
  error types.
- Server APIs: TLS only, authenticate callers, limit upload size and type, delete temp files (e.g. multer `uploads/` in the
  Node sample) right after processing.
- Mobile: ask for camera/NFC permission with clear usage strings; do not keep captured frames after the session.
- Recognition runs locally in the native library; the only network step in the samples is the dynamic session activation
  (an unlock message which is generated before any image acquisition). Do not add uploads of images/results to third
  parties unless the customer asks.
