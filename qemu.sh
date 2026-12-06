#~/SM-B310E/build/qemu/build/qemu-system-arm -M b310e,boot-mode=ours -serial stdio -d int --trace sc6530_lcdc_refresh -drive file=~/spreadtrum_flash/flash.bin,format=raw,if=none,id=nor -drive file=~/Documents/blue-os/build_sc6530_modern/blueos.bin,format=raw,if=none,id=os -chardev pty,id=usb0 -global sc6530_usb.chardev=usb0
~/SM-B310E/build/qemu/build/qemu-system-arm -M b310e,boot-mode=ours \
  -drive if=none,id=os,format=raw,file=build_sc6530_modern/blueos.bin \
  -drive file=~/spreadtrum_flash/flash.bin,format=raw,if=none,id=nor \
  -D qemu.log -d int --trace sc6530_lcdc_refresh --trace sc6530_uart_tx \
  -monitor telnet:127.0.0.1:4548,server,nowait
