# F16SOP / U8MAD instruction encoding (PowerVR GE8300, BVNC 22.102.54.38)

Mesa has no encoding for this instruction (`# F16SOP` is an empty stub in
`pco_isa.py`, also upstream on 2026-12-28). Imagination's public manual describes
what it does but not the bits. Everything below was measured on the TrimUI Smart
Pro by running probe shaders and solving for the inputs. No vendor binary was
read or disassembled.

All of it is one P0 instruction (group `oporg = p0`), 1 cycle, writing `w0`/`w1`.
The forms below take S0-S2 only, and the group must **not** contain the upper
source field that Mesa normally emits even when it is unused; otherwise the
destination is misread. Some MAD layouts did read three more sources, but that is
not understood well enough to use.

## Lengths

| byte 5 | jop (byte 4 bits 0-2) | length |
|---|---|---|
| bit 7 = 0 | 0-5 | 6 bytes |
| bit 7 = 1, bit 6 = 0 | 0-5 | 10 bytes |
| bit 7 = 1, bit 6 = 1 | 0-5 | 11 bytes |
| bit 7 = 1, bit 6 = 1 | 6, 7 (MAD) | 14 bytes |

## Bytes

`94` = main_op `sngl`, sngl_op `f16sop` (`84` behaves the same).

jop: 0 add, 1 sub, 2 min, 3 max, 5 rsub, **6 = U8MAD** (4 clamped UNORM8 results in
w0), **7 = F16 MAD** (w0 = t0,t1 and w1 = t2,t3 as packed F16).

MAD modes compute four independent terms `t = A*E + V`:

| field | t0 | t1 | t2 | t3 |
|---|---|---|---|---|
| E selector | b1[3:0] | b2[3:0] | b1[7:4] | b2[7:4] |
| 1-E | b3.0 | b3.2 | b3.1 | b3.3 |
| V off | b3.4 | b3.6 or b4.3 | b3.5 | (V code 7) |
| A selector | b6[3:0] | b7[3:0] | b6[7:4] | b7[7:4] |
| -A | b8.0 | b8.2 | b8.1 | b8.3 |
| V is U8 | b8.4 | b8.6 | b8.5 | always U8 |
| A is U8 | b10.0 | b10.2 | b10.1 | b10.3 |
| E is U8 | b10.4 | b10.6 | b10.5 | b10.7 |
| V selector | b11[3:0] | b12[3:0] | b11[7:4] | b12[7:4] |
| -V | b13.4 | b13.6 | b13.5 | ? |

Selector codes, F16: 0 S0.lo, 1 S0.hi, 3 S2.lo, 4 S2.hi, 7 zero, 10 S1.lo, 11 S1.hi.
Code 2 is S1 as F32 (mode 7 only). U8: 8-11 = the four bytes of S0.

"V off" still evaluates `V*0`: if the selected V has a NaN or infinity bit
pattern the result is 0 or 255. Always select code 7 (zero) as well.

## Verified instructions

`out = src + dst*(1 - src.a)`, S0 = dst RGBA8, S1 = src.rg F16, S2 = src.ba F16,
max error 0.63/255 (alpha is computed as `src.a*(1-dst.a) + dst.a` because t3's V
is U8 only):

    94 44 b4 0f 06 c0 a8 49 00 00 87 3a bb 00

`out = src * src.a` in F16, exact to F16 rounding:

    94 44 74 f8 07 c0 3a 4b 00 00 00 00 00 00
