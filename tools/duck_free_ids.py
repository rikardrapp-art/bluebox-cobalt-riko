"""List parameter-definition ids that are free in the stock 1.5.2 image and
in Cobalt (for the FX duck ids, duck_params.h).
Usage: python3 tools/duck_free_ids.py /path/to/BLUEBOX.BIN"""
import sys,pathlib,re
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]/'tests'))
from firmware_harness import *
def definitions(image):
    u=machine(image);heap=[0xc0010000]
    def allocate(u):
        a=heap[0];heap[0]=(a+u.reg_read(UC_ARM_REG_R0)+15)&~15;u.reg_write(UC_ARM_REG_R0,a)
    stub(u,0x8103128,allocate)
    call(u,0x8134cb8,0)
    return bytes(u.mem_read(0xc0010000,0x3934))
st=definitions(stock)
used_stock={i for i in range(0x3934//28) if st[i*28:(i+1)*28]!=bytes(28)}
# ids Cobalt's sources define (hex constants in #defines and STOCK_DEF calls)
src=pathlib.Path(__file__).resolve().parents[1]/'src'
cobalt=set()
for f in src.glob('*.[ch]'):
    for m in re.finditer(r'0x(1[0-9a-f]{2}|20[0-9a])u?\b',f.read_text()):cobalt.add(int(m.group(1),16))
free=[i for i in range(0x150,0x20a) if i not in used_stock and i not in cobalt]
print('stock uses in 0x1d7..0x209:',' '.join(hex(i) for i in sorted(used_stock) if 0x1d7<=i<0x20a))
print('free in stock and Cobalt (0x150..0x209):',' '.join(hex(i) for i in free))
