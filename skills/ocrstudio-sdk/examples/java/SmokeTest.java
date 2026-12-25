// OCR Studio SDK smoke test (Java / JNI). Works with the desktop jars and (as a pattern) on Android.
// Build: javac -cp <jar> SmokeTest.java
// Run:   OCRSTUDIO_SIGNATURE=... java -Djava.library.path=<sdk>/bin -cp <jar>:. SmokeTest <config.ocr> <image> [mask] [session_type]
import ai.ocrstudio.sdk.*;

public class SmokeTest {
  static { System.loadLibrary("jniocrstudiosdk"); }

  static String esc(String s) { return s.replace("\\", "\\\\").replace("\"", "\\\""); }

  public static void main(String[] args) {
    if (args.length < 2) {
      System.err.println("Usage: SmokeTest <config.ocr> <image> [target_mask=*] [session_type=document_recognition]");
      System.exit(1);
    }
    String signature = System.getenv("OCRSTUDIO_SIGNATURE");
    if (signature == null || signature.isEmpty()) {
      System.err.println("Set OCRSTUDIO_SIGNATURE (value from the delivery's doc/README.md)");
      System.exit(1);
    }
    boolean showValues = "1".equals(System.getenv("OCRSTUDIO_SHOW_VALUES"));
    String mask = args.length > 2 ? args[2] : "*";
    String sessionType = args.length > 3 ? args[3] : "document_recognition";

    OCRStudioSDKInstance instance = null;
    OCRStudioSDKSession session = null;
    OCRStudioSDKImage image = null;
    int exit = 1;
    try {
      System.out.println("LibraryVersion: " + OCRStudioSDKInstance.LibraryVersion());
      instance = OCRStudioSDKInstance.CreateFromPath(args[0]);
      System.out.println("Engine description:\n" + instance.Description());

      String params = "{\"session_type\": \"" + esc(sessionType) + "\", \"target_group_type\": \"default\", "
          + "\"target_masks\": [\"" + esc(mask) + "\"]}";
      session = instance.CreateSession(signature, params);

      // Session activation - required by most deliveries. Uncomment and implement requestActivation(), which sends the
      // unlock request to the activation server through the customer's backend and returns the reply message.
      // if (session.IsLocked()) {
      //   OCRStudioSDKString unlockRequest = session.UnlockRequest();
      //   String unlockResponse = requestActivation(unlockRequest.CStr());
      //   unlockRequest.delete();
      //   session.Unlock(unlockResponse);
      // }

      image = OCRStudioSDKImage.CreateFromFile(args[1], 0, 25000, 25000);
      session.ProcessImage(image);

      OCRStudioSDKResult result = session.CurrentResult();   // borrowed from the session
      int n = result.TargetsCount();
      System.out.println("Targets: " + n + ", all final: " + result.AllTargetsFinal());
      for (int i = 0; i < n; ++i) {
        OCRStudioSDKTarget target = result.TargetByIndex(i);
        System.out.println("Target " + i + ": " + target.Description());
        OCRStudioSDKItemIterator it = target.ItemsBegin("string");   // iterators are owned: delete them
        OCRStudioSDKItemIterator end = target.ItemsEnd("string");
        try {
          for (; !it.IsEqualTo(end); it.Step()) {
            OCRStudioSDKItem item = it.Item();                           // borrowed
            String value = showValues ? item.Value() : "<" + item.Value().length() + " chars>";
            System.out.printf("  %-32s accepted=%-5s %s%n", item.Name(), item.Accepted(), value);
          }
        } finally {
          it.delete();
          end.delete();
        }
      }
      exit = n > 0 ? 0 : 3;
    } catch (RuntimeException e) {          // SWIG: "CRITICAL!: <Type> exception caught: <Message>"
      System.err.println("SDK error: " + e.getMessage());
    } finally {
      if (image != null) image.delete();
      if (session != null) session.delete();
      if (instance != null) instance.delete();
    }
    System.exit(exit);
  }
}
