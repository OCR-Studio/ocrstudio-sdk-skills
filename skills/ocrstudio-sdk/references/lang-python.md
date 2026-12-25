# Python (Linux, Windows)

SWIG module: `bindings/python/ocrstudiosdk.py` + native `bin/_pyocrstudiosdk.so` (Linux) / `_pyocrstudiosdk.pyd`
(Windows), which depends on `libocrstudiosdk.so` / `ocrstudiosdk.dll`.

## 1. Match the module to the interpreter (do this first)

The native module is bound to one Python minor version (check the package to know which one).
For any other version, rebuild:

- Linux: `cd samples/ocrstudiosdk_sample_python && rm -rf build swig swig-*/ && bash build_python_wrapper.sh ../../bin <X.Y>`
  (args: path to the dir with `libocrstudiosdk.so`, target Python version). Needs `g++`, `make`, `cmake` (minimum version:
  check the sample's `CMakeLists.txt`), Python headers (`python3-dev` or the official `python:*` images). It builds SWIG
  from the tarball bundled in the package, then writes `bin/_pyocrstudiosdk.so` and `bindings/python/ocrstudiosdk.py`.
  The new module's RUNPATH is the absolute path of that `bin/` - build in the final location (e.g. `/opt/ocrstudio`) or
  set `LD_LIBRARY_PATH`.
- Windows: `cd samples\ocrstudiosdk_sample_python && python build_python.py` (x64; `Win32` arg for 32-bit). Needs
  CMake and Visual Studio (version: check `build_python.py` in the package); uses the bundled `swigwin-*.zip`.
- Run the build with the same interpreter (venv activated) that production uses.

Check: `python -c "import ocrstudiosdk; print(ocrstudiosdk.OCRStudioSDKInstance.LibraryVersion())"`.

## 2. Import

```python
import os, sys
SDK = os.environ["OCRSTUDIO_SDK_DIR"]
sys.path[:0] = [os.path.join(SDK, "bindings", "python"), os.path.join(SDK, "bin")]
if os.name == "nt":
    os.add_dll_directory(os.path.join(SDK, "bin"))      # Python 3.8+ ignores PATH for dependent DLLs
import ocrstudiosdk as ocr                              # Linux: LD_LIBRARY_PATH must include SDK/bin for prebuilt modules
```
Prefer vendoring `ocrstudiosdk.py` + the native module into the customer's package (e.g. `myapp/_vendor/ocrstudio/`)
over `sys.path` hacks; keep the native library path configurable.

## 3. Adapter

```python
import base64, json, threading

class OcrStudioError(RuntimeError): ...

class DocumentRecognizer:
    """One per process."""
    def __init__(self, config_path: str, signature_provider):
        self._signature = signature_provider()          # never log it
        self._instance = ocr.OCRStudioSDKInstance.CreateFromPath(
            config_path, json.dumps({"enable_lazy_initialization": False}))
        self._lock = threading.Lock()

    def description(self) -> dict:
        return json.loads(self._instance.Description())

    def recognize_bytes(self, data: bytes, masks: list[str]) -> dict:
        params = {"session_type": "document_recognition", "target_group_type": "default",
                  "target_masks": masks, "options": {"enableMultiThreading": "true"}}
        with self._lock:
            try:
                session = self._instance.CreateSession(self._signature, json.dumps(params))
                # Session activation (most deliveries) - enable and implement request_activation():
                # if session.IsLocked():
                #     session.Unlock(request_activation(session.UnlockRequest().CStr()))   # customer backend
                image = ocr.OCRStudioSDKImage.CreateFromBase64FileBuffer(
                    base64.b64encode(data).decode("ascii"), 0, 25000, 25000)
                session.ProcessImage(image)
                return json.loads(session.CurrentResult().Serialize().CStr())   # convert before release
            except RuntimeError as e:                    # SWIG: "CRITICAL!: <Type> exception caught: <Message>"
                raise OcrStudioError(str(e)) from None
            finally:
                image = session = None                   # drop native objects promptly
```
- **Session activation** (most deliveries): right after `CreateSession`, if the session is locked, send
  `UnlockRequest().CStr()` to the activation server through the customer's backend and pass the reply to `Unlock()`
  (`session-workflows.md` §10). Raise a distinct error when it fails.
- **Byte input: the Python binding has no typemaps for `unsigned char*`.** `CreateFromFileBuffer`, `CreateFromBuffer`,
  `CreateFromPixelBuffer`, `CreateFromYUV*` and `OCRStudioSDKInstance.CreateFromBuffer` reject `bytes`
  (`TypeError: Wrong number or type of arguments`). Use `CreateFromBase64FileBuffer(b64_str, ...)` for uploads/bytes,
  `CreateFromFile(path)` for files, and `CreateFromPath` for the config. Raw camera pixels: encode to PNG/JPEG first
  (e.g. with Pillow/OpenCV) and pass base64.
- `Serialize()` returns `OCRStudioSDKString` → `.CStr()`.
- Iteration without serialization:
  ```python
  it = target.ItemsBegin("string")
  while not it.IsEqualTo(target.ItemsEnd("string")):
      item = it.Item(); fields[item.Name()] = item.Value(); it.Step()
  ```

Smoke test: `examples/python/smoke_test.py`.
