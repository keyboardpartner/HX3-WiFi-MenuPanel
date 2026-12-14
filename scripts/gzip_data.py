"""PlatformIO pre-script: create/update the *.gz copies of web files in data/.

The web server prefers "<file>.gz" over "<file>" (serveStatic), so the .gz files
must always match their source. They are regenerated on every PlatformIO run
(build, buildfs, uploadfs) whenever the content differs.
"""
import gzip
import io
import os

Import("env")  # noqa: F821 (provided by PlatformIO/SCons)

GZIP_FILES = ["style.css", "favicon.ico", "logo.gif"]


def gzip_bytes(data):
    # mtime=0 gives reproducible output, so unchanged sources do not cause git diffs
    buf = io.BytesIO()
    with gzip.GzipFile(filename="", mode="wb", fileobj=buf, compresslevel=9, mtime=0) as gz:
        gz.write(data)
    return buf.getvalue()


def update_gz_files(data_dir):
    for name in GZIP_FILES:
        src = os.path.join(data_dir, name)
        dst = src + ".gz"
        if not os.path.isfile(src):
            print("gzip_data: %s not found, skipped" % name)
            continue
        with open(src, "rb") as f:
            packed = gzip_bytes(f.read())
        if os.path.isfile(dst):
            with open(dst, "rb") as f:
                if f.read() == packed:
                    continue
        with open(dst, "wb") as f:
            f.write(packed)
        print("gzip_data: updated %s.gz (%d bytes)" % (name, len(packed)))


update_gz_files(env.subst("$PROJECT_DATA_DIR"))  # noqa: F821
