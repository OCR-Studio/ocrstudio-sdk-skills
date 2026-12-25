# C API (and FFI from Go, Rust, Swift-on-Linux, Ruby, ...)

Headers: `bindings/c/cocrstudiosdk/*.h` (`c_ocr_studio_instance.h`, `_session.h`, `_image.h`, `_result.h`,
`_processing_config.h`, `_string.h`, `_common.h`; mobile/Flutter also `_image_system.h`).
Library: `libcocrstudiosdk.so` / `cocrstudiosdk.dll` + `lib/cocrstudiosdk.lib` / `libcocrstudiosdk.dylib`.
Read `samples/ocrstudiosdk_sample_c/readme_c_interface.txt` for the ownership rules.

## Conventions

- Every function returns `int`: `0` = success, non-zero = error with text in `COCRStudioSDKErrorMessage`:
  ```c
  char buf[1024];
  COCRStudioSDKErrorMessage err = { buf, sizeof(buf) };
  ```
- Handles are `void*` typedefs. **Owned** handles (`COCRStudioSDKInstance`, `COCRStudioSDKSession`,
  `COCRStudioSDKImage`, `COCRStudioSDKResult`, `COCRStudioSDKItem`, `COCRStudioSDKItemIterator`,
  `COCRStudioSDKProcessingConfig`) must be destroyed with `*Destroy(&handle, &err)`. **Ref** handles
  (`...Ref`) are borrowed from the library and never destroyed.
- Get a borrowed ref from an owned object with `*GetRef(&owned, &ref, &err)` (image, result, item, processing config).
- Instance functions take a **pointer to** the instance handle (`&instance`); session functions take the handle by value.
- `COCRStudioSDKString` is a plain struct; strings returned as `const char**` are owned by the library object they came from.
- No delegates/callbacks in the C API. Use `instruction_code` in the target description for guidance.
- Errors are never thrown across the boundary - safe for FFI from any language.

## Core sequence

```c
COCRStudioSDKInstance inst = NULL; COCRStudioSDKSession ses = NULL; COCRStudioSDKImage img = NULL;
COCRStudioSDKImageRef img_ref = NULL; COCRStudioSDKResultRef res = NULL;

if (COCRStudioSDKInstanceCreateFromPath(&inst, config_path, NULL, &err)) goto fail;
if (COCRStudioSDKInstanceCreateSession(&inst, &ses, signature, session_json, &err)) goto fail;
/* Session activation (most deliveries) - see "Session activation" below:
 * int locked = 0;
 * if (COCRStudioSDKSessionIsLocked(ses, &locked, &err)) goto fail;
 * if (locked) {
 *   COCRStudioSDKString request; const char* request_str = NULL; char response[4096];
 *   if (COCRStudioSDKSessionUnlockRequest(ses, &request, &err)) goto fail;
 *   COCRStudioSDKStringCStr(&request, &request_str, &err);
 *   int ok = request_activation(request_str, response, sizeof(response));   (customer backend -> activation server)
 *   COCRStudioSDKStringDestroy(&request, &err);
 *   if (!ok || COCRStudioSDKSessionUnlock(ses, response, &err)) goto fail;
 * }
 */
if (COCRStudioSDKImageCreateFromFile(&img, image_path, 0, 25000, 25000, &err)) goto fail;
if (COCRStudioSDKImageGetRef(&img, &img_ref, &err)) goto fail;
if (COCRStudioSDKSessionProcessImage(ses, img_ref, &err)) goto fail;
if (COCRStudioSDKSessionCurrentResult(ses, &res, &err)) goto fail;
/* COCRStudioSDKResultTargetsCount / TargetByIndex / TargetItemsBegin+End / ItemIteratorIsEqual / Step / Item ... */
fail:
  if (img) COCRStudioSDKImageDestroy(&img, &err);
  if (ses) COCRStudioSDKSessionDestroy(&ses, &err);
  if (inst) COCRStudioSDKInstanceDestroy(&inst, &err);   /* normally kept for the process lifetime */
```
Iterators from `COCRStudioSDKTargetItemsBegin/End` are owned: destroy both after the loop.
`COCRStudioSDKResultSerialize(res, &string, &err)` gives the whole result as JSON (destroy the string afterwards with
`COCRStudioSDKStringDestroy`) - the simplest way to hand results to another language.

## Session activation

Most deliveries require session activation: right after `CreateSession`, if the session is locked, send `UnlockRequest()`
to the activation server through the customer's backend and pass the reply to `Unlock()` (`session-workflows.md` §10).
C API: `COCRStudioSDKSessionIsLocked(ses, &locked, &err)`, `COCRStudioSDKSessionUnlockRequest(ses, &string, &err)`
(destroy the string with `COCRStudioSDKStringDestroy`), `COCRStudioSDKSessionUnlock(ses, response, &err)`. The HTTP call
is made by the host language, not by the SDK. Full commented-out example: `examples/c/smoke_test.c`.

## FFI tips

- **Go (cgo)**: `#cgo CFLAGS: -I${SRCDIR}/sdk/bindings/c`, `#cgo LDFLAGS: -L${SRCDIR}/sdk/bin -lcocrstudiosdk -Wl,-rpath,...`.
  Pinning work to OS threads is not required, but never share a session between goroutines; use a worker pool.
- **Rust**: generate bindings with `bindgen` from the headers; wrap each owned handle in a struct implementing `Drop`
  that calls the matching `*Destroy`; tie `Ref` lifetimes to the owner (`PhantomData<&'a Session>`).
- **Swift (Linux/server)**: module map over the C headers; same ownership rules.
- **Dart**: the Flutter plugin is exactly this pattern (`ffigen.yaml` + `lib/*.dart`) - reuse it for Dart CLI/server on Linux.

Smoke test: `examples/c/`.
