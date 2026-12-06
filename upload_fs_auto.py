Import("env")

def after_upload(source, target, env):
    print("=== Uploading LittleFS filesystem ===")
    # Upload the file system only for the environment in use (USB or OTA).
    # Run PlatformIO through its own Python, so "pio" doesn't have to be in PATH.
    env.Execute('"$PYTHONEXE" -m platformio run -e %s -t uploadfs' % env["PIOENV"])

env.AddPostAction("upload", after_upload)
