// OCR Studio SDK smoke test (C# / .NET 6+).
// Run: OCRSTUDIO_SIGNATURE=... OCRSTUDIO_SDK_DIR=<sdk> dotnet run -- <config.ocr> <image> [mask] [session_type]
// Linux: also export LD_LIBRARY_PATH=<sdk>/bin (csocrstudiosdk.so depends on libocrstudiosdk.so).
using System;
using ocrstudio;

static class SmokeTest
{
    static string Esc(string s) => s.Replace("\\", "\\\\").Replace("\"", "\\\"");

    static int Main(string[] args)
    {
        if (args.Length < 2)
        {
            Console.Error.WriteLine("Usage: SmokeTest <config.ocr> <image> [target_mask=*] [session_type=document_recognition]");
            return 1;
        }
        var signature = Environment.GetEnvironmentVariable("OCRSTUDIO_SIGNATURE");
        if (string.IsNullOrEmpty(signature))
        {
            Console.Error.WriteLine("Set OCRSTUDIO_SIGNATURE (value from the delivery's doc/README.md)");
            return 1;
        }
        bool showValues = Environment.GetEnvironmentVariable("OCRSTUDIO_SHOW_VALUES") == "1";
        string mask = args.Length > 2 ? args[2] : "*";
        string sessionType = args.Length > 3 ? args[3] : "document_recognition";

        try
        {
            Console.WriteLine($"LibraryVersion: {OCRStudioSDKInstance.LibraryVersion()}");
            using var instance = OCRStudioSDKInstance.CreateFromPath(args[0]);
            Console.WriteLine($"Engine description:\n{instance.Description()}");

            string sessionParams = $"{{\"session_type\": \"{Esc(sessionType)}\", \"target_group_type\": \"default\", " +
                                   $"\"target_masks\": [\"{Esc(mask)}\"]}}";
            using var session = instance.CreateSession(signature, sessionParams);

            // Session activation - required by most deliveries. Uncomment and implement RequestActivation(), which sends
            // the unlock request to the activation server through the customer's backend and returns the reply message.
            // if (session.IsLocked())
            // {
            //     using var unlockRequest = session.UnlockRequest();
            //     string unlockResponse = RequestActivation(unlockRequest.CStr());
            //     session.Unlock(unlockResponse);
            // }

            using var image = OCRStudioSDKImage.CreateFromFile(args[1], 0, 25000, 25000);
            session.ProcessImage(image);

            var result = session.CurrentResult();          // borrowed from the session
            int n = result.TargetsCount();
            Console.WriteLine($"Targets: {n}, all final: {result.AllTargetsFinal()}");
            for (int i = 0; i < n; ++i)
            {
                var target = result.TargetByIndex(i);
                Console.WriteLine($"Target {i}: {target.Description()}");
                using var it = target.ItemsBegin("string");     // iterators are owned: dispose them
                using var end = target.ItemsEnd("string");
                for (; !it.IsEqualTo(end); it.Step())
                {
                    var item = it.Item();
                    string value = showValues ? item.Value() : $"<{item.Value().Length} chars>";
                    Console.WriteLine($"  {item.Name(),-32} accepted={item.Accepted(),-5} {value}");
                }
            }
            return n > 0 ? 0 : 3;
        }
        catch (Exception e)                                // SWIG: "CRITICAL!: <Type> exception caught: <Message>"
        {
            Console.Error.WriteLine($"SDK error: {e.Message}");
            return 1;
        }
    }
}
