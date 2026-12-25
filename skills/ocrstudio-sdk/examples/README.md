# Smoke tests

Minimal, correct lifecycles for each desktop/server binding. Use them to verify an installation and as a starting
point for the customer's adapter. All of them:

- take `<config.ocr> <image> [target_mask=*] [session_type=document_recognition]`,
- read the signature from the environment variable `OCRSTUDIO_SIGNATURE` (never from a file or argument, never printed),
- contain session activation (`IsLocked` → `UnlockRequest` → activation server → `Unlock`) as commented-out code right
  after `CreateSession` - uncomment it and implement the request to the activation server for deliveries that require
  activation (most do; `references/session-workflows.md` §10),
- print the library version, the session types of the config, and per target its type and field names with the
  `accepted` flag; field values are masked unless `OCRSTUDIO_SHOW_VALUES=1` (results are personal data),
- release every native object,
- exit `0` if at least one target was recognized, `3` if none, `1` on error.

| Folder | Build / run (Linux shown; adapt paths for Windows/macOS) |
|---|---|
| `cpp/` | `cmake -S . -B build -DOCRSTUDIO_SDK_DIR=/path/OCRStudioSDK-Ubuntu && cmake --build build && ./build/smoke_test cfg.ocr img.jpg` |
| `c/` | `gcc smoke_test.c -I$SDK/bindings/c -L$SDK/bin -lcocrstudiosdk -Wl,-rpath,$SDK/bin -o smoke_test_c` |
| `python/` | `python3 smoke_test.py --sdk $SDK cfg.ocr img.jpg` (module must match the interpreter - `references/lang-python.md`) |
| `java/` | `javac -cp $SDK/bindings/java/jniocrstudiosdkjar.jar SmokeTest.java && java -Djava.library.path=$SDK/bin -cp $SDK/bindings/java/jniocrstudiosdkjar.jar:. SmokeTest cfg.ocr img.jpg` |
| `csharp/` | `OCRSTUDIO_SDK_DIR=$SDK dotnet run -- cfg.ocr img.jpg` (Linux: `LD_LIBRARY_PATH=$SDK/bin`) |
| `node/` | `OCRSTUDIO_NODE_ADDON=$SDK/bin/nodeocrstudiosdk.node node smoke_test.js cfg.ocr img.jpg` (Windows/macOS packages) |
