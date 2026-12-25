# Deployment, packaging and scaling

## Contents
1. What to ship
2. Linux
3. Windows
4. macOS
5. Runtime-specific notes
6. Concurrency and scaling patterns
7. Startup, health and observability
8. Upgrading the SDK

## 1. What to ship

For each target OS/CPU: the native library for the chosen binding, its glue (jar / .py / .cs / .node), the `*.ocr`
config, and the language runtime the binding was built for. Ship only the libraries you use: on macOS each binding
library is self-contained (~45 MB each), on Linux the Python/C# modules need `libocrstudiosdk.so` next to them, while the
JNI library is self-contained.

## 2. Linux

- Library lookup: the samples link with `-Wl,-rpath,../../bin` (relative to the *current directory*, fragile).
  In production use an absolute or `$ORIGIN`-relative rpath, or set `LD_LIBRARY_PATH`, or install to `/opt/ocrstudio/lib`
  and add it to `/etc/ld.so.conf.d/` + `ldconfig`.
  ```
  # This example assumes that libocrstudiosdk.so is deployed in the same folder as the executable ($ORIGIN).
  g++ app.cpp -std=c++11 -I/opt/ocrstudio/include -L/opt/ocrstudio/bin -locrstudiosdk -Wl,-rpath,'$ORIGIN'
  ```
- `_pyocrstudiosdk.so` and `csocrstudiosdk.so` have no RUNPATH: `libocrstudiosdk.so` must be found via
  `LD_LIBRARY_PATH` or ldconfig.
- Check with `ldd <lib> | grep "not found"`.

## 3. Windows

- x64 DLLs built with MSVC; install the VC++ x64 redistributable shipped in the package (`vcredist_x64.exe`) or
  ship the app-local CRT DLLs (`MSVCP140.dll`, `VCRUNTIME140.dll`, `VCRUNTIME140_1.dll`).
- DLL search: put `ocrstudiosdk.dll` (and the binding DLL) next to the `.exe`, or add the folder with
  `SetDefaultDllDirectories/AddDllDirectory`. Python 3.8+ ignores `PATH` for dependent DLLs: call
  `os.add_dll_directory(r"C:\path\to\bin")` before `import ocrstudiosdk`.
- C++: link `lib/ocrstudiosdk.lib`, include `include/`; the sample `.vcxproj` files show the settings.
- Services: run as a Windows service or IIS app pool with the DLL folder accessible to the service account.

## 4. macOS

- Downloads are quarantined: `xattr -dr com.apple.quarantine <sdk>` during development. For distribution, sign the
  dylibs with the app's Developer ID and notarize; embed them in `Contents/Frameworks` and set
  `install_name_tool -add_rpath @executable_path/../Frameworks`.
- `DYLD_LIBRARY_PATH` is stripped for SIP-protected binaries (e.g. `/usr/bin/java` launched via some wrappers, shells
  from `/bin`): prefer rpath / absolute `System.load` paths over environment variables.
- Check dependencies with `otool -L <lib>`.

## 5. Runtime-specific notes

- **JVM**: `System.loadLibrary("jniocrstudiosdk")` + `-Djava.library.path=<bin>`; or `System.load("/abs/path/libjniocrstudiosdk.so")`.
  Load once (static initializer). Add the jar to the classpath / local Maven repo (`mvn install:install-file`) or Gradle `files(...)`.
- **.NET**: `DllImport("csocrstudiosdk")` - the native lib must be resolvable by that name: next to the assembly
  (`csocrstudiosdk.dll` / `libcsocrstudiosdk.so`), via `NativeLibrary.SetDllImportResolver`, or Mono `dllmap`
  (`App.config` in the sample maps it to `./csocrstudiosdk.so`).
- **Python**: the prebuilt module only works on the exact Python minor version it was built for. Rebuild for the deployment interpreter if needed.
- **Node.js**: N-API addon (ABI-stable across Node versions).

## 6. Concurrency and scaling patterns

Facts: instance creation is expensive and memory-heavy; sessions are cheap relative to it; `ProcessImage` is a
synchronous CPU-bound call. Patterns:

| Runtime | Pattern |
|---|---|
| Server / Desktop | One instance per process. A bounded thread pool (≈ number of cores); each task creates its own session, processes, converts, releases. |
| Mobile | One instance per app, created on a background thread at app start; one session per scan; frames processed on a single background executor, dropping frames while busy. |

Horizontal scaling: stateless recognition service (`POST /recognize`) with N replicas, each holding one instance; put
long-running or bursty workloads behind a queue. Memory limits in Kubernetes must cover the instance plus peak sessions.

## 7. Startup, health and observability

- Create the instance at startup (not lazily on the first request) and fail fast with a clear message if the config/library
  is missing. Optionally create and release one session to validate the signature and masks.
- Readiness probe = instance created. Liveness probe must not run recognition.
- Log `OCRStudioSDKInstance.LibraryVersion()`, config file name and size, enabled session types (from `Description()`) at startup.
- Metrics: processing time per image, result `accepted` ratio, timeouts, exceptions by type. No personal data in logs.

## 8. Upgrading the SDK

- Read `doc/CHANGELOG.txt` of the new delivery.
- Replace binaries, bindings, headers and config together - they are versioned as one.
- Re-generate SWIG modules you built yourself (Python/PHP/C#) against the new headers.
- Re-run the smoke tests and the customer's regression set of document images.
