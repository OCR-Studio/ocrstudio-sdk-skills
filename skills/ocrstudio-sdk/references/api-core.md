# OCR Studio SDK core API

The C++ headers in `include/ocrstudiosdk/` are the source of truth; every other binding mirrors them.
Namespace `ocrstudio`. Classes: `OCRStudioSDKInstance`, `OCRStudioSDKSession`, `OCRStudioSDKImage`,
`OCRStudioSDKResult`, `OCRStudioSDKTarget`, `OCRStudioSDKItem`, `OCRStudioSDKItemIterator`,
`OCRStudioSDKProcessingConfig`, `OCRStudioSDKDelegate`, `OCRStudioSDKString`, `OCRStudioSDKException`.

## Contents
1. Lifecycle
2. Instance
3. Session parameters (JSON)
4. Session options
5. Session
6. Image
7. Delegate (runtime messages)
8. Errors
9. Ownership and memory
10. Threading and performance
11. Naming across bindings

## 1. Lifecycle

```
LibraryVersion()                                   static, no license needed
instance = CreateFromPath(config.ocr, init_json)   once per process
instance.Description()                             what this config supports
session  = instance.CreateSession(signature, session_json [, delegate])
if session.IsLocked(): session.Unlock(activation_backend(session.UnlockRequest()))   most deliveries; session-workflows.md §10
[session.RegisterConfig(processing_config)]        two-sided / interactive flows only
loop: image = Image.CreateFrom...(...)
      session.ProcessImage(image)                  or ProcessData(json) for RFID data
      result = session.CurrentResult()             accumulated result so far
      stop when result.TargetsCount() > 0 && result.AllTargetsFinal()   (also true for an empty result)
release image(s), session; keep instance for the next request
```

## 2. Instance

| Method | Notes |
|---|---|
| `static CreateFromPath(const char* config_path, const char* init_json = nullptr)` | Usual choice on servers/desktop. |
| `static CreateFromBuffer(unsigned char* buf, int size, const char* init_json = nullptr)` | Config already in memory (mobile assets, encrypted storage). Java/Dart pass only the byte array. |
| `static CreateStandalone(const char* init_json = nullptr)` | Only for libraries with an embedded config; throws otherwise. |
| `static LibraryVersion()` | Version string of the native library. Good for health checks/logs. |
| `Description()` | JSON (see below). |
| `CreateSession(signature, session_json, delegate = nullptr)` | `const`; returns an owned pointer; created sessions are independent from each other. |

Init JSON (all keys optional):

```json
{
  "enable_lazy_initialization": true,     // default true: allocate internals on first use
  "enable_delayed_initialization": false, // default false: true = defer engine init to first CreateSession
  "initialization_num_threads": 0         // 0 = unlimited threads during initialization
}
```

Guidance: servers that must be ready before taking traffic → `lazy=false, delayed=false` (pay the cost at instance creation).
Mobile apps that want a fast start → default (`lazy=true`), created on a background thread.

`Description()` format:

```json
{
  "session_types": ["document_recognition", "video_recognition", "face_matching", "liveness_detection", "kyc_process"],
  "target_groups": [
    { "target_group_type": "default", "targets": ["are.id.type1", "..."], "target_masks": ["are.*", "..."] }
  ]
}
```

Only the session types listed are available with this config. Use this at startup to validate the configured masks
and to fail fast with a clear message.

## 3. Session parameters (JSON)

```json
{
  "session_type": "document_recognition",
  "target_group_type": "default",
  "target_masks": ["deu.id.*", "mrz.*"],
  "output_modes": ["field_geometry", "character_alternatives"],
  "options": { "sessionTimeout": "5.0", "enableMultiThreading": "true" }
}
```

- `session_type` (required): `document_recognition` (still images), `video_recognition` (camera/video stream,
  including two-sided), `face_matching`, `liveness_detection`, `kyc_process` (document → face verification →
  liveness). Availability depends on the config.
- `target_group_type` (required): usually `"default"`. A target group is one internal engine; a config can have several.
  It is guaranteed that no target type can be present in multiple internal engines with the same target group type. Used
  for automatic document selection, e.g. if available in the config: target group type `"anydoc"` with target
  mask `"*"` runs automatic selection across all available documents.
- `target_masks` (optional): a string or array of strings, `*` wildcards allowed (`"are.id.*"`, `"*id*"`, `"*"`).
  All enabled targets must be in **one** target group or session creation throws. Narrower masks are preferred but
  not required.
- `output_modes` (optional): `"field_geometry"` (field quads) and/or `"character_alternatives"`. A single string is
  also accepted by the engine (the mobile samples pass `"field_geometry"`).
- `options` (optional): see next section. **All values are strings.**

Typical mask name convention: `<iso3 country>.<doc kind>.<variant>` such as `deu.id.type1`, `usa.passport.*`. There are
other mask types such as `mrz.*`, if the target is not tied to a specific country. Groups usable in processing configs:
`anyid`, `anydrvlic`, `anyrp`, `anypassport`, subject to availability. Always read the real list from `Description()`.

## 4. Session options

| Option | Values | Default | Effect |
|---|---|---|---|
| `enableMultiThreading` | `"true"`/`"false"` | `true` | Parallel internal algorithms within one session. |
| `extractTemplateImages` | `"true"`/`"false"` | `false` | Adds rectified document page images to the result (`image` items). |
| `sessionTimeout` | seconds, e.g. `"5.0"` | `0.0` server configs, `5.0` mobile configs | Video sessions become final after this time. `0` = no timeout. Samples use `"10.0"` for two-sided scans. |
| `fraudAttemptEnabled` | `"true"`/`"false"` | `false` | Fraud/authenticity checks; adds `fraud_attempt` items. Must be included in the license/config. |
| `imageAnalysisEnabled` | `"true"`/`"false"` | `false` | Detects modifications of document images. |
| `oneShotKYCEnabled` | `"true"`/`"false"` | `false` | Compares the document photo with the presenter's face in the **same** image. Only for configs that support it; otherwise errors. |
| `currentDate` | `"dd.MM.yyyy"` | - | Used by the mobile samples together with fraud checks (e.g. expiry validation). |

Unknown options may be rejected by the engine; only use options from this table or the customer's documentation.

## 5. Session

| Method | Notes |
|---|---|
| `ProcessImage(const Image&)` | Synchronous; updates the accumulated result. Call repeatedly for video frames. |
| `ProcessData(const char* json)` | Feeds non-image data (RFID chip MRZ/photo). See `session-workflows.md`. |
| `CurrentResult()` | Reference owned by the session; changes after each `Process*`. |
| `RegisterConfig(const ProcessingConfig&)` | Interactive/two-sided configuration; call right after `CreateSession`. |
| `Reset()` | Back to the initial state; reuse the session for a new document with the same params. |
| `Description()` | JSON: `session_type`, `locked`, `target_group_type`, `targets`, `options`, `output_modes`. |
| `IsLocked()`, `UnlockRequest()`, `Unlock(response)` | License activation. See `session-workflows.md`. |
| `Suspend()`, `Resume()` | Deprecated since 1.4.0. Do not use. |

`OCRStudioSDKProcessingConfig::CreateFromJSON(path)` / `CreateFromBuffer(data, size)` create the interactive config.

## 6. Image

Factories (all return owned objects):

| Factory | Use for |
|---|---|
| `CreateFromFile(path, page=0, max_w=25000, max_h=25000)` | PNG, JPG, TIF (multi-page via `page`). |
| `CreateFromFileBuffer(bytes, size, page, max_w, max_h)` | Uploaded/encoded file bytes. |
| `CreateFromBase64FileBuffer(b64, page, max_w, max_h)` | Base64 of an encoded file (JSON APIs). |
| `CreateFromPixelBuffer(bytes, size, w, h, bytes_per_line, bytes_per_channel, PixelFormat)` | Raw pixels (RGBA from Android Bitmap, BGRA from iOS/Flutter). `bytes_per_channel` is 1 for 8-bit. |
| `CreateFromBuffer(bytes, size, w, h, bytes_per_line, channels)` | Raw pixels by channel count. |
| `CreateFromYUVSimple(nv21, size, w, h)` | Android NV21. |
| `CreateFromYUV(y, ysz, y_row, y_px, u, usz, u_row, u_px, v, vsz, v_row, v_px, w, h, YUVFormat)` | Android `YUV_420_888` planes (CameraX). |
| `CreateEmpty()` | Placeholder. |
| `PagesCount(path)`, `PageName(path, n)` | Multi-page files. |

Pixel formats: `G, GA, AG, RGB, BGR, BGRA, ARGB, RGBA` (`OCRSTUDIOSDK_PIXEL_FORMAT_*`).
YUV formats: `NOT_SET, NV21, 420_888` (`OCRSTUDIOSDK_YUV_FORMAT_*`).

Operations: `RotateByNinety(n)` (clockwise), `CropByRect(x,y,w,h)` (intended for Industrial OCR regions of interest),
`CropByQuad(json,w,h)`, `Scale(w,h)`, `DeepCopy*`, `ShallowCopy*` (invalid after the source is deleted), `ExportBase64JPEG()`,
`ExportPixelBufferLength()`/`ExportPixelBuffer()`, `Width/Height/BytesPerLine/Channels`.
`max_width/max_height` set the limits for valid images: the factory throws if the image exceeds them, which protects
from JPEG bombs.
`RotateByNinety(0)` is not a no-op in every binding (it may copy the buffer) - skip the call when rotation is 0.

## 7. Delegate (runtime messages)

Subclass `OCRStudioSDKDelegate` and implement `Callback(const char* json_message)`; pass it to `CreateSession`.
Optional. Needed for guidance UIs in video/two-sided/KYC flows. Message `type` values: `detection_result`,
`segmentation_result` (geometry to draw), `instruction` (`data.instruction`, e.g. `"provide_selfie_photo"`),
`common` (`message` text, e.g. the custom strings from the processing config), `session_end`.
- The callback runs on the thread that calls `ProcessImage`. Do not block it; post to the UI thread.
- Keep the delegate object alive at least as long as the session (e.g. store it as a class member, to avoid
  garbage collecting its object while the session keeps using it).

## 8. Errors

C++ throws `ocrstudio::OCRStudioSDKException` with `Type()` and `Message()`. SWIG bindings rethrow as the
language's runtime exception with the text `"CRITICAL!: <Type> exception caught: <Message>"` (Python `RuntimeError`,
Java `java.lang.RuntimeException`, PHP `Exception`; in C# catch `System.Exception` - the SWIG code mapping used there
is not a standard one). C API functions return non-zero and fill
`COCRStudioSDKErrorMessage{buffer, buffer_size}`. Dart throws `OCRStudioSDKException`.
Wrap every SDK call at the adapter boundary and translate to the application's errors. Typical causes are listed in
`troubleshooting.md`.

## 9. Ownership and memory

- Factory methods (`Create*`, `DeepCopy*`, `CreateSession`) return heap objects **owned by the caller**.
- `CurrentResult()`, `TargetByIndex()`, `Item()`, `Item().Image()` return references **owned by the session**.
- `ItemsBegin()`/`ItemsEnd()` iterators are values in C++, but **owned objects** in the C API and the SWIG bindings:
  destroy/delete/dispose them after the loop.
- C++: hold owned objects in `std::unique_ptr`. Java: call `.delete()` explicitly, do not rely on the garbage collector.
  C#: `Dispose()`/`using`, as in Java, call explicitly without relying on GC. Python: drop references (`del`) promptly;
  the GC does not see native size and thus we cannot trust its heuristics. Dart: `dispose()`. C: `*Destroy(&handle)`.
- A configured instance can occupy hundreds of MB. Never create one per request. Except for lazy initialization (if it is
  enabled), the instance does not change during processing, and thus can and should be reused.
- Per-session memory grows with image size and enabled outputs; release sessions and images as soon as the result
  is converted.

## 10. Threading and performance

What the SDK guarantees explicitly: an instance is configured once and spawns sessions; sessions own their state; sessions
are independent from each other and are safe to use in multiple threads even if bound to the same instance. Shared
resources (e.g. lazily initialized parts of instance configuration) are mutex-protected internally.
Recommended model:
- One `Instance` per process, shared read-only. Create sessions from it on any thread.
- One `Session` per request/scan, used by one thread at a time. Never share sessions across concurrent requests.
- Bound concurrency with a worker pool. Set `enableMultiThreading` to `"false"` only if you want to guarantee single-threaded
  execution per session; by default leave it `"true"`, oversubscription is handled internally by the library.
- `initialization_num_threads` limits threads during instance creation only.
- On mobile, run instance creation and frame processing off the main thread, drop frames while one is processing,
  avoid cropping or otherwise preprocessing frames unless specifically instructed by OCR Studio (`CropByRect` is
  intended for Industrial OCR targets scanned through a region of interest), pass the camera's native format
  (YUV) instead of converting to RGBA.

## 11. Naming across bindings

| C++ | C | Java / C# / Python / PHP / Node | Obj-C (iOS) | Dart (Flutter) |
|---|---|---|---|---|
| `OCRStudioSDKInstance::CreateFromPath` | `COCRStudioSDKInstanceCreateFromPath` | `OCRStudioSDKInstance.CreateFromPath` | `[[OBJCOCRStudioSDKInstance alloc] initFromPath:withJsonInstanceInitParams:]` | `OCRStudioSDKInstance.createFromPath` |
| `instance->CreateSession` | `COCRStudioSDKInstanceCreateSession` (no delegate) | `CreateSession(sig, params[, delegate])` | `createSession:withJsonSessionParams:withDelegate:` | `createSession(sig, Map)` |
| `session->ProcessImage(img)` | `COCRStudioSDKSessionProcessImage` | `ProcessImage` | `processImage:` (takes `ImageRef`) | `processImage` |
| `session->CurrentResult()` | `COCRStudioSDKSessionCurrentResult` | `CurrentResult()` | `currentResult` | `currentResult()` |
| `it.Step()`, `it != end` | `COCRStudioSDKItemIteratorStep/IsEqual` | `Step()`, `IsEqualTo(end)` | `step`, `isEqualTo:` | `step()`, `isEqual()` |

SWIG bindings keep the C++ PascalCase names; Obj-C and Dart use lowerCamelCase.
