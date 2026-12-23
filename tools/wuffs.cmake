# SPDX-License-Identifier: GPL-3.0-or-later
# Fetch the same single-file C decoder for both targets. No network on cache hits.
set(WUFFS_DIR "${CMAKE_CURRENT_LIST_DIR}/../.deps")
set(revision "f2828ab7f9c1df8ae4a0494ca623e69e0d99ef1e")
set(digest "5b2475dcc2488cace29dc9e62d94b509c2176b8a5e0529387c8c4d369784ad6b")
file(MAKE_DIRECTORY "${WUFFS_DIR}")
file(DOWNLOAD
    "https://raw.githubusercontent.com/google/wuffs/${revision}/release/c/wuffs-v0.4.c"
    "${WUFFS_DIR}/wuffs-v0.4.c" EXPECTED_HASH "SHA256=${digest}" TLS_VERIFY ON TIMEOUT 60)
