#!/bin/bash
set -e

BOARD_NAME="airpi_h5000m"
SOC_NAME="mt7987"
VERSION_NAME="SP2"
ATF_DIR="atf-20260123"
ATF_CFG="$ATF_DIR/configs/${SOC_NAME}_${BOARD_NAME}_defconfig"
RAMBOOT_CFG="mt798x_atf/mt7987-ram.config"
TOOLCHAIN="aarch64-linux-gnu-"

# 1. 清理旧的输出文件
rm -rf output/ output_gpt/ *.log
mkdir -p output
mkdir -p "$ATF_DIR/configs"

# 2. 执行仓库自带的清理
CLEAN=1 BOARD=$BOARD_NAME VERSION=$VERSION_NAME ./build.sh || true

# 3. 准备 H5000M 的 ATF eMMC 配置
cat > "$ATF_CFG" <<'EOF'
_PLAT_MT7987=y
_BOOT_DEVICE_EMMC=y
EMERG_MEM_DUMP=1
MTK_ETH_USE_I2P5G_PHY=1
MTK_ETH_I2P5G_PHY_FW_LOAD=1
# _DUAL_FIP is not set
EOF

# 4. 生成 GPT 分区表
# 厂家的 sysupgrade 固件(kernel 4.5M, rootfs 96M) 完美兼容 mt7987-airpi_h5000m.json 
# (自带的 json 分配了 30MB 给 kernel，7GB 给 rootfs)
SDMMC=1 VERSION=2026 ./generate_gpt.sh

# 5. 编译固件
BOARD=$BOARD_NAME VERSION=$VERSION_NAME ./build.sh

# 6. 提取并重命名 eMMC 启动产物
LATEST_FIP=$(ls -t output/fip-*.bin 2>/dev/null | head -n 1)
LATEST_BL2=$(ls -t output/bl2-*.img 2>/dev/null | head -n 1)
GPT_FILE=$(ls -t output_gpt/gpt-${SOC_NAME}-${BOARD_NAME}.sdmmc-*.bin 2>/dev/null | head -n 1)

if [ -n "$LATEST_FIP" ]; then
    cp -f "$LATEST_FIP" output/h5000m-fip.bin
fi

if [ -n "$LATEST_BL2" ]; then
    cp -f "$LATEST_BL2" output/h5000m-bl2.img
fi

if [ -n "$GPT_FILE" ] && [ -f "$GPT_FILE" ]; then
    cp -f "$GPT_FILE" output/h5000m-gpt.bin
else
    echo "错误：未找到 H5000M SDMMC GPT 文件" >&2
    exit 1
fi

# 7. 单独编译 UART RAMBOOT BL2，用于 mtk_uartboot 救砖加载 FIP
if [ -e "$ATF_DIR/makefile" ]; then
    ATF_MKFILE="makefile"
else
    ATF_MKFILE="Makefile"
fi

rm -rf "$ATF_DIR/build"
mkdir -p "$ATF_DIR/build"
cp -f "$RAMBOOT_CFG" "$ATF_DIR/build/.config"
make -C "$ATF_DIR" olddefconfig
make -C "$ATF_DIR" -f "$ATF_MKFILE" clean CONFIG_CROSS_COMPILER="$TOOLCHAIN" CROSS_COMPILER="$TOOLCHAIN"
make -C "$ATF_DIR" -f "$ATF_MKFILE" all CONFIG_CROSS_COMPILER="$TOOLCHAIN" CROSS_COMPILER="$TOOLCHAIN" -j "$(nproc)"

if [ -f "$ATF_DIR/build/$SOC_NAME/release/bl2.bin" ]; then
    cp -f "$ATF_DIR/build/$SOC_NAME/release/bl2.bin" output/h5000m-bl2.bin
else
    echo "错误：未生成 UART RAMBOOT BL2" >&2
    exit 1
fi

# 8. 只保留精简产物
rm -rf output_gpt
find output/ -type f ! -name "h5000m-*.bin" ! -name "h5000m-bl2.img" -delete

echo "======================================"
echo "编译打包完成！请查看 output 目录："
ls -lh output/
echo "======================================"
