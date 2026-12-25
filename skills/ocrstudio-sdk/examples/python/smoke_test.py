#!/usr/bin/env python3
"""OCR Studio SDK smoke test (Python binding).

Usage:
    OCRSTUDIO_SIGNATURE=... python3 smoke_test.py --sdk <OCRStudioSDK-Ubuntu|Windows> <config.ocr> <image> [mask] [session_type]

The native module must match this interpreter's version (see references/lang-python.md).
"""
import argparse
import json
import os
import sys


def load_sdk(sdk_dir):
    bin_dir = os.path.join(sdk_dir, "bin")
    sys.path[:0] = [os.path.join(sdk_dir, "bindings", "python"), bin_dir]
    if os.name == "nt" and hasattr(os, "add_dll_directory"):
        os.add_dll_directory(bin_dir)
    import ocrstudiosdk  # noqa: E402  (Linux: LD_LIBRARY_PATH must contain bin/ for the prebuilt module)
    return ocrstudiosdk


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--sdk", required=True, help="path to OCRStudioSDK-<Platform>")
    ap.add_argument("config")
    ap.add_argument("image")
    ap.add_argument("mask", nargs="?", default="*")
    ap.add_argument("session_type", nargs="?", default="document_recognition")
    a = ap.parse_args()

    signature = os.environ.get("OCRSTUDIO_SIGNATURE", "")
    if not signature:
        print("Set OCRSTUDIO_SIGNATURE (value from the delivery's doc/README.md)", file=sys.stderr)
        return 1
    show_values = os.environ.get("OCRSTUDIO_SHOW_VALUES") == "1"

    try:
        ocr = load_sdk(a.sdk)
    except ImportError as e:
        print(f"Cannot import the Python binding: {e}\n"
              "Rebuild it for this interpreter (references/lang-python.md) and/or set LD_LIBRARY_PATH.",
              file=sys.stderr)
        return 1

    instance = session = image = None
    try:
        print("LibraryVersion:", ocr.OCRStudioSDKInstance.LibraryVersion())
        instance = ocr.OCRStudioSDKInstance.CreateFromPath(a.config)
        desc = instance.Description()
        try:
            print("Session types:", json.loads(desc).get("session_types"))
        except ValueError:
            print("Engine description:", desc)

        params = {"session_type": a.session_type, "target_group_type": "default", "target_masks": [a.mask]}
        session = instance.CreateSession(signature, json.dumps(params))

        # Session activation - required by most deliveries. Uncomment and implement request_activation(), which sends
        # the unlock request to the activation server through the customer's backend and returns the reply message.
        # if session.IsLocked():
        #     unlock_request = session.UnlockRequest().CStr()
        #     session.Unlock(request_activation(unlock_request))

        image = ocr.OCRStudioSDKImage.CreateFromFile(a.image, 0, 25000, 25000)
        session.ProcessImage(image)

        result = session.CurrentResult()
        n = result.TargetsCount()
        print(f"Targets: {n}, all final: {result.AllTargetsFinal()}")
        for i in range(n):
            target = result.TargetByIndex(i)
            print(f"Target {i}: {target.Description()}")
            it, end = target.ItemsBegin("string"), target.ItemsEnd("string")
            while not it.IsEqualTo(end):
                item = it.Item()
                value = item.Value() if show_values else f"<{len(item.Value())} chars>"
                print(f"  {item.Name():32} accepted={str(item.Accepted()):5} {value}")
                it.Step()
        return 0 if n > 0 else 3
    except RuntimeError as e:  # SWIG: "CRITICAL!: <Type> exception caught: <Message>"
        print(f"SDK error: {e}", file=sys.stderr)
        return 1
    finally:
        image = session = instance = None  # release native objects


if __name__ == "__main__":
    sys.exit(main())
