#!/bin/bash
# 构建用来模拟 WebKit AppCache 损坏的测试 ELF。
#
# 产物：
#   installer-simulate-once.elf   —— 所有缓存下载都失败，直到用户点
#                                   "清除 WebKit 数据并重试"；清完之后这一次
#                                   会成功（把整条修复流程从头到尾跑一遍）
#   installer-simulate-always.elf —— 缓存下载永远失败，重试也报错
#                                   （测"问题依旧"这个终态分支）
#
# 结束时会把正常的（SIMULATE=0）installer.elf 还原回去。
#
# 在仓库根目录用：
#   bash tools/build_cache_corruption_test_elfs.sh
# 或者在 SDK 容器里：
#   docker run --rm -v "$(pwd)":/src -w /src ps5-webkit-autoloader-sdk \
#       bash tools/build_cache_corruption_test_elfs.sh

set -e
cd "$(dirname "$0")/.."

build() {
    local mode="$1"
    if [ -x /opt/ps5-payload-sdk/bin/prospero-clang ]; then
        make clean all "SIMULATE=$mode"
    else
        echo "  (no local SDK - building via Docker ps5-webkit-autoloader-sdk)"
        docker run --rm -v "$(pwd)":/src -w /src ps5-webkit-autoloader-sdk \
            make clean all "SIMULATE=$mode"
    fi
}

echo "=== [1/3] SIMULATE=1 (fail until clear, then heal) ==="
build 1
cp installer.elf installer-simulate-once.elf

echo "=== [2/3] SIMULATE=2 (always fail) ==="
build 2
cp installer.elf installer-simulate-always.elf

echo "=== [3/3] Restoring normal SIMULATE=0 build ==="
build 0

echo ""
echo "Done. Test payloads (send to PS5 via elfldr / Payload Manager):"
ls -la installer.elf installer-simulate-once.elf installer-simulate-always.elf
