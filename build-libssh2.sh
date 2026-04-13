#!/bin/bash
# libssh2 を 3DS (armv6k) 向けにクロスコンパイルするスクリプト
# 3DS newlib の不足ヘッダ/型不一致をパッチして対応

set -e

export DEVKITPRO=/opt/devkitpro
export DEVKITARM=$DEVKITPRO/devkitARM
export PATH=$DEVKITARM/bin:$DEVKITPRO/portlibs/3ds/bin:$DEVKITPRO/tools/bin:$PATH

PORTLIBS=$DEVKITPRO/portlibs/3ds
LIBSSH2_VERSION=1.11.0
LIBSSH2_URL="https://github.com/libssh2/libssh2/releases/download/libssh2-${LIBSSH2_VERSION}/libssh2-${LIBSSH2_VERSION}.tar.gz"
WORKDIR=/tmp/libssh2-build
SRC=$WORKDIR/libssh2-${LIBSSH2_VERSION}
COMPAT_HEADER=$WORKDIR/compat_3ds.h

mkdir -p "$WORKDIR"
cd "$WORKDIR"

echo ">>> Downloading libssh2 ${LIBSSH2_VERSION}..."
if [ ! -f libssh2.tar.gz ]; then
    curl -L -o libssh2.tar.gz "$LIBSSH2_URL"
fi
if [ ! -d "$SRC" ]; then
    tar xf libssh2.tar.gz
fi

# --- compat_3ds.h: 3DS newlib の欠如型/関数を補完 ---
cat > "$COMPAT_HEADER" << 'EOF'
#ifndef COMPAT_3DS_H
#define COMPAT_3DS_H

/* 3DS newlib には sys/uio.h / struct iovec がない */
#ifndef _SYS_UIO_H
#ifndef _STRUCT_IOVEC
#define _STRUCT_IOVEC
struct iovec {
    void         *iov_base;
    unsigned int  iov_len;
};
#endif
#endif

#endif /* COMPAT_3DS_H */
EOF
echo ">>> Created $COMPAT_HEADER"

cd "$SRC"

echo ">>> Applying 3DS compatibility patches..."

# --- Patch: mbedtls.h / mbedtls.c / crypto.h の unsigned long → size_t ---
# ARM 32bit では size_t = unsigned int だが unsigned long は 4bytes でも型が異なりエラーになる
python3 - <<'PYEOF'
import re, sys

files_to_patch = [
    "src/mbedtls.h",
    "src/mbedtls.c",
    "src/crypto.h",
]

# 関数パラメータ/宣言で使われる unsigned long を size_t に変換
# 対象パターン: unsigned long が変数名の直前にある (引数・宣言コンテキスト)
def patch_unsigned_long(content):
    # 関数シグネチャ内の unsigned long xxx (xxx はパラメータ名)
    patched = re.sub(
        r'\bunsigned long\b(\s+)(\w)',
        lambda m: 'size_t' + m.group(1) + m.group(2),
        content
    )
    return patched

changed = []
for path in files_to_patch:
    try:
        with open(path) as f:
            original = f.read()
    except FileNotFoundError:
        print(f"  SKIP (not found): {path}")
        continue

    if "/* 3DS size_t patch applied */" in original:
        print(f"  Already patched: {path}")
        continue

    patched = patch_unsigned_long(original)
    if patched != original:
        # ファイル先頭にパッチ適用マーカーを追加
        patched = "/* 3DS size_t patch applied */\n" + patched
        with open(path, "w") as f:
            f.write(patched)
        changed.append(path)
        print(f"  Patched: {path}")
    else:
        print(f"  No unsigned long found: {path}")

if not changed:
    print("  (no changes needed)")
PYEOF

# --- ビルドディレクトリを再作成 ---
rm -rf build-3ds
mkdir build-3ds
cd build-3ds

echo ">>> Configuring..."
cmake .. \
    -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
    -DCMAKE_TOOLCHAIN_FILE=$DEVKITPRO/cmake/3DS.cmake \
    -DCMAKE_INSTALL_PREFIX="$PORTLIBS" \
    -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY \
    -DCMAKE_C_FLAGS="-march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft -mword-relocations -ffunction-sections -D__3DS__ -include $COMPAT_HEADER" \
    -DCRYPTO_BACKEND=mbedTLS \
    -DBUILD_SHARED_LIBS=OFF \
    -DBUILD_EXAMPLES=OFF \
    -DBUILD_TESTING=OFF \
    -DENABLE_ZLIB_COMPRESSION=OFF \
    -DENABLE_DEBUG_LOGGING=OFF \
    -Dmbedcrypto_INCLUDE_DIR="$PORTLIBS/include" \
    -Dmbedcrypto_LIBRARY="$PORTLIBS/lib/libmbedcrypto.a" \
    -Dmbedtls_INCLUDE_DIR="$PORTLIBS/include" \
    -Dmbedtls_LIBRARY="$PORTLIBS/lib/libmbedtls.a" \
    -Dmbedx509_INCLUDE_DIR="$PORTLIBS/include" \
    -Dmbedx509_LIBRARY="$PORTLIBS/lib/libmbedx509.a"

echo ">>> Building..."
make -j$(sysctl -n hw.logicalcpu)

echo ">>> Installing to $PORTLIBS ..."
sudo make install

echo ""
echo ">>> Done!"
ls -lh "$PORTLIBS/lib/libssh2.a"
