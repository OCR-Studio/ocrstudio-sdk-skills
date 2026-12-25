# Troubleshooting

SWIG bindings report SDK errors as `CRITICAL!: <Type> exception caught: <Message>` - the `<Message>` part is what matters.

## Loading the library

| Symptom | Cause | Fix |
|---|---|---|
| `error while loading shared libraries: libocrstudiosdk.so: cannot open shared object file` | Library not on the loader path; sample rpath `../../bin` is relative to the current directory | Absolute/`$ORIGIN` rpath, `LD_LIBRARY_PATH`, or ldconfig (`deployment.md` §2). |
| Python `ImportError: libpython3.X.so...: cannot open shared object file` (Linux) / `DLL load failed` (Windows) | Prebuilt module made for a different Python version (check the package to know which one) | Rebuild with the sample's `build_python_wrapper.sh` / `build_python.py` for the target Python (`lang-python.md`). |
| Python `ImportError: libocrstudiosdk.so: cannot open shared object file` | `_pyocrstudiosdk.so` has no RUNPATH (prebuilt) | `LD_LIBRARY_PATH=<sdk>/bin`, or rebuild (the rebuilt module records the absolute `bin` path). |
| Python import works on the build machine but not after copying | Rebuilt module's RUNPATH points to the original build tree | Keep the same absolute path in the target (e.g. `/opt/ocrstudio/bin`) or set `LD_LIBRARY_PATH`. |
| `build_python_wrapper.sh` fails with `mkdir: cannot create directory 'build': File exists` | Script is not re-runnable | Delete `build/` (and `swig/`, extracted `swig-*`) before re-running. |
| Java `UnsatisfiedLinkError: no jniocrstudiosdk in java.library.path` | Native lib not found | `-Djava.library.path=<bin>` or `System.load(absPath)`; on Android check `jniLibs/<abi>/`. |
| Java `UnsatisfiedLinkError ... undefined symbol` / `wrong ELF class` | Jar and native lib from different packages/versions, or 32/64-bit mix | Use jar and lib from the same delivery; match ABI. |
| .NET `DllNotFoundException: csocrstudiosdk` | Native lib not next to the assembly / not named as probed | Copy `csocrstudiosdk.dll` / `.so` to the output folder, or `NativeLibrary.SetDllImportResolver`. |
| .NET `BadImageFormatException` | 32-bit (x86 or AnyCPU+Prefer32Bit) process loading the x64 DLL | Build for x64. |
| Windows: `The specified module could not be found` although the DLL is there | Missing VC++ runtime or dependent `ocrstudiosdk.dll` not found | Install `vcredist_x64.exe`; Python 3.8+: `os.add_dll_directory`. |
| macOS: "cannot be opened because the developer cannot be verified" / `code signature invalid` | Quarantine / signing | `xattr -dr com.apple.quarantine`; sign with the app's identity for distribution. |
| macOS: `incompatible architecture (have 'arm64', need 'x86_64')` | Intel process or Rosetta | Run natively on arm64 or request an x86_64 build. |
| Linux: `GLIBC_2.xx not found` / `GLIBCXX_3.4.xx not found` | Too-old distro or Alpine/musl | A distro with a glibc at least as new as the one required by the library (`objdump -T
libocrstudiosdk.so | grep GLIBC_`), Debian/Ubuntu-based image. |
| Android: `dlopen failed: library "libjniocrstudiosdk.so" not found` | ABI folder missing (e.g. only arm64 shipped, device/emulator is x86_64 or armeabi-v7a) or `abiFilters` excludes it | Copy `bin` → `armeabi-v7a`, `bin-64` → `arm64-v8a`, `bin-x86_64` → `x86_64` under `src/main/jniLibs/`. |
| Flutter: `Failed to lookup symbol 'COCRStudioSDK...'` on iOS | Linker dropped the static C API | Keep the `-Wl,-u,_ocrstudiosdk_c_api_anchor` linker flag from the plugin's `Package.swift`. |

## Creating the instance

| Symptom | Cause | Fix |
|---|---|---|
| Exception on `CreateFromPath` | Wrong path/working directory, unreadable file, truncated download, config from another SDK version | Use absolute paths; verify size/hash against the delivery. |
| `CreateStandalone` throws | Library has no embedded config | Use `CreateFromPath/CreateFromBuffer`. |
| Instance creation takes seconds / app start freezes | Large config loaded on the main thread | Create once at startup on a background thread; consider `enable_lazy_initialization`. |
| Out of memory / container killed at startup | Memory limit below config size × workers | Raise limits, fewer worker processes, one instance per process, consider lazy initialization or request smaller config. |

## Creating the session

| Symptom | Cause | Fix |
|---|---|---|
| Session creation fails right after integrating | Signature placeholder left in code, signature copied with spaces/newlines/quotes, or signature from another platform package | Use the 256-char value from **this** package's `doc/README.md`. Trim it. |
| Error mentioning targets/masks | Mask not in the config, or masks from different target groups in one session | Read `Instance.Description()`; use masks from one `target_group_type`. |
| Error for `session_type` | Session type not in this config | Check `Description().session_types`; ask the customer which config they licensed. |
| Error for an option | Unknown option name or non-string value | Use option names from `api-core.md` §4 with string values (`"true"`, `"5.0"`). |
| `oneShotKYCEnabled` errors | Config does not support one-shot KYC | Only enable with configs that support it. |
| Session `IsLocked()` is true / processing refused | Delivery uses dynamic activation | Implement the unlock flow (`session-workflows.md` §10). |

## Processing and results

| Symptom | Cause | Fix |
|---|---|---|
| Garbage / nothing from camera frames | Wrong pixel format or stride (RGBA vs BGRA), YUV planes copied without row stride, frame not rotated to sensor orientation | Use the exact factory for the camera format (`api-core.md` §6), pass row/pixel strides, rotate by sensor rotation. |
| Video session never finishes | `sessionTimeout` "0" and the document never reaches confidence | Set a timeout (e.g. `"5.0"`), guide the user, check finality each frame. |
| "Final" but empty result | `AllTargetsFinal()` is true for empty results | Also require `TargetsCount() > 0`. |
| Values change or crash after the next frame | Using borrowed result objects after `ProcessImage/Reset/release` | Convert or `DeepCopy()` before continuing. |
| Fields have `accepted == false` | Low confidence | Ask the user to rescan or route to manual review. |
| Two-sided flow never asks for the back side | Processing config not registered, or registered config object released | `RegisterConfig` right after `CreateSession`, keep the config alive. |
| No guidance messages in Flutter/RN/C | These wrappers have no delegate | Use `instruction_code` from the target description each frame. |
| RFID check `undefined` | Missing/invalid chip data, wrong `doc_type`, or `ProcessData` called on a new session | Use `specific_type` from the recognition target and the **same** session; pass MRZ without newlines and the photo as base64 JPEG. |

## Stability and performance

| Symptom | Cause | Fix |
|---|---|---|
| Crashes under concurrent load | One session shared between threads | One session per request/thread (`deployment.md` §6). |
| Node server: all requests stall during recognition | Synchronous addon call on the event loop | Separate process pool / job queue. |
| Memory grows steadily (Java/C#/Python) | Native objects not released; GC unaware of native size | `delete()` / `Dispose()` / `del` every image, session, copied result. |
| Memory grows (C++/C) | Missing `unique_ptr` / `*Destroy`, iterators not destroyed in C | Wrap owned objects; destroy C iterators (`COCRStudioSDKItemIteratorDestroy`). |

## Dummy / evaluation package behaviour

With `config_mock_ocrstudio.ocr` (few hundred bytes) the library returns canned output (e.g. one target group with
`test_document`) regardless of input, path or signature. That is expected - wiring can be tested, recognition cannot.
