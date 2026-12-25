---
name: ocrstudio-sdk
description: Integrates the OCR Studio SDK (on-device/on-premise recognition of ID documents, such as ID cards, passports, driver's licenses, with support for face matching, face liveness, RFID/NFC chip checks and more) into a customer's application or infrastructure on any platform - Linux, Windows, macOS servers and desktops, Android, iOS, Flutter, React Native - and any binding (C++, C, Python, Java/Kotlin, C#, Node.js, PHP, Swift/Obj-C, Dart). Use when the user mentions OCR Studio, OCRStudioSDK, ocrstudiosdk, an *.ocr config file, or asks to add, wrap, deploy, containerize, upgrade, or debug document/ID recognition built on this SDK.
license: Proprietary, see LICENSE.txt. Usage of the OCR Studio SDK itself is governed by the customer's OCR Studio license.
metadata:
  sdk-version: "1.4.2"
  package: "OCR Studio SDK"
---

# OCR Studio SDK integration

The OCR Studio SDK is a native recognition engine with thin bindings for many languages.
Every binding exposes the same object model, so the integration logic is the same everywhere:

```
Instance (engine, created once from a *.ocr config)
  └─ Session (one per scan/request, needs the customer's signature + JSON params)
       ├─ IsLocked() → UnlockRequest() → activation server → Unlock(reply)   (when activation is required)
       ├─ ProcessImage(Image) / ProcessData(json)   (repeat for video frames or multiple images)
       └─ CurrentResult() → Targets → Items ("string", "image", "fraud_attempt", ...)
```

Instructions in this skill are written for any coding agent. Paths are relative to this skill's folder.

## Rules that always apply

1. **Never invent API.** Method names and signatures differ slightly between bindings and SDK versions.
   Before writing calls, confirm them in the customer's own SDK package (headers in `include/`,
   generated bindings in `bindings/`, wrapper sources for mobile). The references here describe the version in
   `metadata.sdk-version` above; for anything that differs in the customer's delivery, the delivery wins.
2. **The signature is a license secret.** It is a 256-hex-character string printed in the delivery's
   `doc/README.md` ("Your signature: ..."). It is tied to that copy of the native library. OCR Studio's rule:
   never keep it in asset/config/resource files, only in code, and preferably load it from a server the
   customer controls to minimize exposure. Never log it. Ask the user where it should come from; the
   options per platform are in `references/security.md`.
3. **Expect session activation.** Most deliveries require online activation in addition to the signature: a newly
   created session is locked (`IsLocked()` returns true) and refuses to process images until it is unlocked. Get the
   request with `UnlockRequest()`, send it to the activation server specified with the delivery (through the
   customer's backend, which holds the endpoint and API key), and pass the reply to `Unlock()`. Implement this right
   after every `CreateSession`, before the first `ProcessImage`. Details: `references/session-workflows.md` §10.
4. **Create the engine instance once** per process (it loads a config that can be 100+ MB and takes seconds), on a
   background thread on mobile/UI apps. Reuse it for every session.
5. **Create a new session per document/request, or `Reset()` and reuse an existing one if the new request has exactly
   the same session parameters.** Never share one session between threads or users, and release it when done.
   Multiple sessions can be created from a single engine instance, even in different threads. The sessions are
   independent and will not block each other.
6. **Release native memory deterministically**: `delete()` (Java), `Dispose()` (C#), `dispose()` (Dart),
   `std::unique_ptr` (C++), `*Destroy` (C). Objects returned by `CurrentResult()`, `TargetByIndex()`, `Item()` are
   borrowed from the session: do not use them after the session is reset, released, or processes the next frame.
   Deep-copy (`DeepCopy()` / `Serialize()`) what must outlive it. Do not rely on garbage collector's heuristics
   as it will not reliably know how much native memory is occupied by the object.
7. **Callback delegate implementations must live while the session lives.** There are no internal links to the
   implementation of the callback delegate interface `OCRStudioSDKDelegate`. Ensure that the object is not deleted
   while the session which uses it is active.
8. **Results contain personal data** (names, document numbers, face photos). Do not log results or images in
   production code; keep them in memory or encrypted storage only as long as needed.
9. **Wrap the SDK behind one adapter class/module** in the customer's codebase (e.g. `DocumentRecognizer`) that owns the
   instance, builds session JSON, converts results to the app's own types, and maps SDK exceptions to the app's errors.
   Do not scatter SDK calls across the codebase.

## Workflow

### 1. Discover

- Inspect the customer's project first: language, framework, build system, target OS/CPU, server vs mobile vs
  desktop, sync vs async model, how secrets and config are handled. Do not ask what you can read from the repository.
- Locate the SDK delivery (ask for the path if it is not in the repository).
- If the delivery is an evaluation/"dummy" package (mock config ~300 bytes, README says it is "not intended for recognition"),
  the code can be built and wired up but recognition results are canned. Tell the user; do not "fix" the output.

### 2. Choose the binding

| Customer stack | Use | Read |
|---|---|---|
| C++ service/app (Linux, Windows, macOS) | C++ API, `include/` + `libocrstudiosdk` | `references/lang-cpp.md` |
| C, Go (cgo), Rust (FFI), Swift on Linux, any FFI | C API, `bindings/c` + `libcocrstudiosdk` | `references/lang-c.md` |
| Python (Django, FastAPI, Flask, workers) | SWIG module `ocrstudiosdk.py` + `_pyocrstudiosdk` | `references/lang-python.md` |
| Java/Kotlin/Scala on JVM servers & desktops | JNI jar + `jniocrstudiosdk` | `references/lang-java.md` |
| .NET / C# (Framework, .NET 6+, Mono) | SWIG C# sources + `csocrstudiosdk` | `references/lang-csharp.md` |
| Node.js / TypeScript backends | N-API addon `nodeocrstudiosdk.node` | `references/lang-nodejs.md` |
| PHP | SWIG extension built locally | `references/lang-php.md` |
| Native Android (Java/Kotlin) | JNI jar + `.so` per ABI | `references/platform-android.md` |
| Native iOS (Swift/Obj-C) | Swift package `OCRStudio` (OCRStudioCore + OCRStudioKit) | `references/platform-ios.md` |
| Flutter | FFI plugin `ocrstudiosdk_flutter` | `references/platform-flutter.md` |
| React Native | Native module `ocrstudiosdk` | `references/platform-react-native.md` |
| Other (Go, Rust, Ruby, Elixir...) | C API through that language's FFI | `references/lang-c.md` |

### 3. Read before coding

Always: `references/api-core.md` (object model, JSON formats, options, ownership, threading).
Then the language/platform file from the table, plus as needed:
- `references/session-workflows.md` - recipes for each session type: single image, video stream, two-sided documents,
  face matching, liveness, KYC, RFID/NFC chip verification, fraud checks, session unlock.
- `references/results.md` - how to read targets/items, the `Serialize()` JSON shape, field geometry, images.
- `references/deployment.md` - packaging, library search paths, Docker, Windows/macOS specifics, memory, concurrency
  and scaling patterns for servers.
- `references/security.md` - signature, config and PII handling.
- `references/troubleshooting.md` - symptom → cause → fix.

### 4. Design the integration

Agree on (or infer from the codebase) these points before writing code, and state them in your summary:
- **Session type(s)** needed (`document_recognition`, `video_recognition`, `face_matching`, `liveness_detection`,
  `kyc_process`, ...). Confirm they exist in the customer's config: `Instance.Description()` lists them.
- **Target masks**: it is better to make the target mask the narrowest that covers the documents the customer
  actually expects (e.g. `"deu.id.*"`, `"mrz.*"`), but `"*"` is also OK so long as the mask catches target types
  belonging to one target group. If the same target type is present in multiple target groups, these target groups
  will always have different value of `"target_group_type"`, specify it in the session params to guide which
  target group to choose.
- **Input source**: file path, upload bytes, base64, camera frames (YUV/BGRA), and where rotation/cropping happens.
  Minimize preprocessing of images before passing to the session, the SDK is designed to process raw images coming
  directly from the imaging source.
- **Output contract**: which fields the app needs and in what types; keep the raw result JSON only if needed.
- **Concurrency model** (servers): one shared instance + one session per request, bounded worker pool sized to cores
  and memory. See `references/deployment.md`. Sessions are independent from each other and can run simultaneously.
- **Session activation**: which activation server the delivery uses, and which customer backend endpoint will relay
  the unlock request to it (the app never calls the activation server with the API key directly).
- **Error mapping**: SDK exceptions (bad signature, unknown mask, bad image, failed activation) → the app's error
  types/HTTP codes.

### 5. Implement

- Start from the matching smoke test in `examples/` (C++, C, Python, Java, C#, Node.js). They are minimal, correct
  lifecycles that read the signature from `OCRSTUDIO_SIGNATURE` and never print it. Each contains the session
  activation step as commented-out code: enable it and connect it to the activation backend when the delivery requires it.
- Unlock every new session (`IsLocked()` → `UnlockRequest()` → activation backend → `Unlock()`) before processing.
- Option values are always strings: `"sessionTimeout": "5.0"`, `"enableMultiThreading": "false"`.
- Add configuration for: SDK library path, config path, signature source, target group type and target masks. If you
  use video processing, set the timeout option.
- Add a health/readiness check that creates the instance at startup.

### 6. Package and deploy

Ship the native library for every target OS/ABI, the `*.ocr` config, and the binding glue. Set library search paths
explicitly (rpath, `java.library.path`, `LD_LIBRARY_PATH`, DLL directory). Details: `references/deployment.md`.

### 7. Verify

1. Run the matching `examples/` smoke test with a real sample image and the real config (with the activation step
   enabled if the delivery requires activation): it must print the library version, the engine description and at
   least one recognized target.
2. Run the customer's own build and tests.
Do not report the integration as working on the basis of compilation alone. If you could not run recognition (no real
config, no device, dummy package), say exactly what was and was not verified.

### 8. Report

Summarize: files changed, where the signature/config come from, how sessions are activated, chosen session types and
masks, how to run the smoke test, and any open questions (e.g. which config the customer licensed, whether a session type is included).

## When things go wrong

Check `references/troubleshooting.md` first. The most common causes are: native library not on the search path,
binding built for a different Python/Node/JDK/ABI than the runtime, session not activated (still locked), target mask
not in the config, callback delegate object deleted before the session ended, and using result objects after the
session moved on.
