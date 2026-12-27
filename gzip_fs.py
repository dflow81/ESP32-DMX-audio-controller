# The web UI goes into the file system image gzip-compressed (a third of the size); the web
# server sends "<file>.gz" with the matching header. Short transfers keep the internal
# RAM free – with uncompressed files a browser's parallel downloads ran it below the
# web server's limit and parts of the page came back as "503 busy".
#  data/  →  $BUILD_DIR/fsdata/  (image source); version.txt stays plain (the firmware reads it)
Import("env")
import gzip, os, shutil

src = os.path.join(env["PROJECT_DIR"], "data")
dst = os.path.join(env.subst("$BUILD_DIR"), "fsdata")
GZIP = (".html", ".js", ".css", ".svg", ".json")
SKIP = ("config.json",)   # old local config, never part of the image

shutil.rmtree(dst, ignore_errors=True)
os.makedirs(dst)
for name in sorted(os.listdir(src)):
    path = os.path.join(src, name)
    if not os.path.isfile(path) or name in SKIP:
        continue
    if name.endswith(GZIP):
        with open(path, "rb") as f:
            data = f.read()
        # mtime=0: same content → same bytes (the controller's ETag stays stable)
        with open(os.path.join(dst, name + ".gz"), "wb") as f:
            f.write(gzip.compress(data, 9, mtime=0))
    else:
        shutil.copy2(path, os.path.join(dst, name))
env.Replace(PROJECT_DATA_DIR=dst)
