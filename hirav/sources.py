#!/usr/bin/env python3
# hirav/sources.py -- writes hirav/sources.mk: the sources Hira-V builds, by library, from upstream's own lists
# (lib/jxl_lists.cmake, which build_cleaner.py keeps; brotli's c/common, c/dec, c/enc as its CMakeLists globs them).
# Run from the libjxl folder after moving to a new release:  python3 hirav/sources.py > hirav/sources.mk
#
# This file is Hira-V's (MPL-2.0); libjxl's own files are BSD-3-Clause.
import glob, os, re, sys

here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
lists = open(os.path.join(here, "lib/jxl_lists.cmake")).read()


def cmake_list(name):
    m = re.search(r"set\(%s\n(.*?)\n\)" % name, lists, re.S)
    if not m:
        sys.exit("sources.py: %s not in lib/jxl_lists.cmake" % name)
    return ["lib/" + f.strip() for f in m.group(1).split("\n") if f.strip().endswith(".cc")]


def put(var, files):
    print("%s := \\" % var)
    for f in sorted(files):
        print("  %s \\" % f)
    print("")


print("# hirav/sources.mk -- written by hirav/sources.py from lib/jxl_lists.cmake and brotli's tree. Do not edit.")
print("# JXL_DEC: the decoder (jxl_dec-obj, with the box and JPEG-reconstruction sources, as upstream's JPEGXL_ENABLE_BOXES")
print("# and JPEGXL_ENABLE_TRANSCODE_JPEG add them); JXL_ENC: the encoder (jxl_enc-obj); JXL_CMS: jxl_cms (on skcms).")
put("JXL_DEC_SRCS", cmake_list("JPEGXL_INTERNAL_DEC_SOURCES") + cmake_list("JPEGXL_INTERNAL_DEC_BOX_SOURCES")
    + cmake_list("JPEGXL_INTERNAL_DEC_JPEG_SOURCES"))
put("JXL_ENC_SRCS", cmake_list("JPEGXL_INTERNAL_ENC_SOURCES"))
put("JXL_CMS_SRCS", cmake_list("JPEGXL_INTERNAL_CMS_SOURCES"))
for part in ("common", "dec", "enc"):
    put("BROTLI_%s_SRCS" % part.upper(),
        [os.path.relpath(f, here) for f in glob.glob(os.path.join(here, "third_party/brotli/c/%s/*.c" % part))])
