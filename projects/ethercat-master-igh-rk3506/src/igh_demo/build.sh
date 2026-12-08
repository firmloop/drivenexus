# RK3506 为 ARMv7-A 32 位 armhf 平台，使用 SDK 内 arm-none-linux-gnueabihf 交叉工具链；
# 下方 prebuilts 目录按实际 RK3506 SDK 内 arm 工具链路径调整（SDK 目录名以本地 prebuilts/gcc/linux-x86/arm/... 为准）。
export PATH=../../../prebuilts/gcc/linux-x86/arm/arm-none-linux-gnueabihf/bin:$PATH

arm-none-linux-gnueabihf-gcc ec_master_test_RK3568_MADHT1505BA1.c  -I ../ethercat_igh/include/ -L ../ethercat_igh/lib/ -g -lpthread -lethercat -o example

arm-none-linux-gnueabihf-gcc Rockchip_MADHT1505BA1.c -I ../ethercat_igh/include/ -L ../ethercat_igh/lib/ -g -lethercat -lpthread -shared -fPIC -o libmadht1505ba1.so

arm-none-linux-gnueabihf-gcc rk_test_two.c  -I ../ethercat_igh/include/ -L ../ethercat_igh/lib/ -L ./ -g -lmadht1505ba1 -lethercat -lpthread -o rk_test_two

arm-none-linux-gnueabihf-gcc rk_test.c  -I ../ethercat_igh/include/ -L ../ethercat_igh/lib/ -L ./ -g -lmadht1505ba1 -lethercat -lpthread -o rk_test
