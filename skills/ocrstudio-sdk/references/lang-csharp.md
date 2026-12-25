# C# / .NET (Windows, Linux)

Namespace `ocrstudio`. Sources: `bindings/csharp/csocrstudiosdk/*.cs` (SWIG-generated; compile them into the customer's
project or a small class library). Native: `csocrstudiosdk.dll` (Windows, depends on `ocrstudiosdk.dll`) /
`csocrstudiosdk.so` (Linux, depends on `libocrstudiosdk.so`). `DllImport("csocrstudiosdk")`.

## Project setup (.NET 6+ / SDK-style)

```xml
<PropertyGroup>
  <PlatformTarget>x64</PlatformTarget>
  <AllowUnsafeBlocks>true</AllowUnsafeBlocks>
</PropertyGroup>
<ItemGroup>
  <Compile Include="$(OcrStudioSdkDir)/bindings/csharp/csocrstudiosdk/*.cs" Link="OcrStudio/%(Filename)%(Extension)" />
  <!-- Windows -->
  <None Include="$(OcrStudioSdkDir)/bin/csocrstudiosdk.dll;$(OcrStudioSdkDir)/bin/ocrstudiosdk.dll"
        Condition="'$(OS)' == 'Windows_NT'" CopyToOutputDirectory="PreserveNewest" Link="%(Filename)%(Extension)" />
  <!-- Linux -->
  <None Include="$(OcrStudioSdkDir)/bin/csocrstudiosdk.so;$(OcrStudioSdkDir)/bin/libocrstudiosdk.so"
        Condition="'$(OS)' != 'Windows_NT'" CopyToOutputDirectory="PreserveNewest" Link="%(Filename)%(Extension)" />
</ItemGroup>
```
- The sample projects target .NET Framework (version: see the sample `.csproj`) / Mono (`xbuild`, `mono ...exe`, `App.config` `dllmap`). For .NET 6+
  the `dllmap` is ignored: .NET probes `csocrstudiosdk.so` and `libcsocrstudiosdk.so` in the app folder. On Linux the
  loader still has to find `libocrstudiosdk.so` (dependency of `csocrstudiosdk.so`, no RUNPATH): set `LD_LIBRARY_PATH` to
  the app folder or use `NativeLibrary.SetDllImportResolver` + preload `libocrstudiosdk.so` with `NativeLibrary.Load`.
- Must be a 64-bit process (`x64`, no `Prefer32Bit`).
- If the shipped `csocrstudiosdk.so` does not match the customer's runtime, rebuild it: `samples/ocrstudiosdk_sample_cs/build_csharp_wrapper.sh ../../bin` (CMake + bundled SWIG).

## Usage

Byte buffers are proper `byte[]` here (typemaps applied), and the methods take an explicit size:

```csharp
public sealed class DocumentRecognizer : IDisposable
{
    private readonly OCRStudioSDKInstance _instance;
    private readonly string _signature;

    public DocumentRecognizer(string configPath, string signature)
    {
        _signature = signature;
        _instance = OCRStudioSDKInstance.CreateFromPath(configPath, "{\"enable_lazy_initialization\": false}");
    }

    public string RecognizeToJson(byte[] file, string sessionJson)
    {
        using var session = _instance.CreateSession(_signature, sessionJson);
        // Session activation (most deliveries) - enable and implement RequestActivation():
        // if (session.IsLocked())
        // {
        //     using var request = session.UnlockRequest();
        //     session.Unlock(RequestActivation(request.CStr()));   // customer backend -> activation server
        // }
        using var image = OCRStudioSDKImage.CreateFromFileBuffer(file, file.Length, 0, 25000, 25000);
        session.ProcessImage(image);
        using var json = session.CurrentResult().Serialize();   // OCRStudioSDKString
        return json.CStr();                                      // convert before disposal
    }

    public void Dispose() => _instance.Dispose();
}
```
- Item iterators from `ItemsBegin()`/`ItemsEnd()` are owned and `IDisposable`:
  `using var it = target.ItemsBegin("string");` (results, targets and items are borrowed and need no disposal).
- **Session activation** (most deliveries): right after `CreateSession`, if the session is locked, send `UnlockRequest()`
  to the activation server through the customer's backend and pass the reply to `Unlock()` (`session-workflows.md` §10).
  `UnlockRequest()` returns a disposable `OCRStudioSDKString`.
- Wrap calls in `try/catch (Exception e)`; SDK errors carry `"CRITICAL!: <Type> exception caught: <Message>"`.
- Delegates: subclass `OCRStudioSDKDelegate`, override `Callback(string json_message)`, keep the instance in a field
  (directors are enabled in the C# module).
- ASP.NET Core: register `DocumentRecognizer` as a singleton created at startup; run recognition in a bounded
  `Channel`/`SemaphoreSlim`-limited background worker or `Task.Run` with a concurrency cap; one session per request.

Smoke test: `examples/csharp/SmokeTest.cs`.
