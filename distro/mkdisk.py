"""拼一块硬盘镜像。布局（1 扇区 = 512 字节）：

  扇区 0            boot.img（446 字节以内的引导代码）+ 分区表 + 0x55AA
  扇区 1 ~          core.img（GRUB 主体）
  扇区 PART_START ~ ext4 分区
"""
import struct
import sys

out, boot, core, part, start = sys.argv[1:6]
start = int(start)
boot = bytearray(open(boot, "rb").read())
core = open(core, "rb").read()
assert len(boot) == 512
assert 512 + len(core) <= start * 512, "core.img 太大，会压到分区"

with open(part, "rb") as f:
    f.seek(0, 2)
    sectors = f.tell() // 512
    f.seek(0)

    # 分区表第一项，16 字节：可启动标志、起始 CHS（作废，填 FE FF FF）、
    # 类型 0x83 = Linux、结束 CHS、起始扇区、扇区数
    entry = struct.pack("<B3sB3sII", 0x80, b"\xfe\xff\xff", 0x83, b"\xfe\xff\xff", start, sectors)
    boot[446:510] = entry + bytes(48)
    boot[510:512] = b"\x55\xaa"

    with open(out, "wb") as d:
        d.write(boot)
        d.write(core)
        d.seek(start * 512)
        while chunk := f.read(1 << 20):
            d.write(chunk)
