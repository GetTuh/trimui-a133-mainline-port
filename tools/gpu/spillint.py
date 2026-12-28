#!/usr/bin/env python3
"""Shaders with more values alive than there are registers, and the exact result they must draw.
spillint.py shader <kind> <n>                      prints the fragment shader
spillint.py check <kind> <n> <raw> <width> <height>  compares an image of vkfs (out=, w=, h=) with it
kind: 1 one spilled value per instruction, 2 two, 3 abs/neg and vectors made from them; n: number of vec4 (spills from about 64).
See the number of spilled values with PCO_DEBUG_PRINT=stats,fs."""
import sys
M = 0xffffffff
K = lambda i: (i * 2654435761) % 65521
A = lambda i, n: (i * 37) % n
B = lambda i, n: (i * 23 + 5) % n

def shader(k, n):
    o = ["#version 450", "layout(location = 0) out vec4 color;", "void main() {",
         "\tuvec4 s = uvec4(gl_FragCoord.xyxy) + uvec4(1u, 2u, 3u, 4u);", "\tuvec4 q = s;"]
    for i in range(n):
        o.append(f"\tq = (q.yzwx ^ (s << {i % 7}u)) + {K(i)}u; " + (f"vec4 v{i} = vec4(q & 4095u);" if k == 3 else f"uvec4 v{i} = q;"))
    o.append("\tvec4 r = vec4(s);" if k == 3 else "\tuvec4 r = s;")
    for i in range(n):
        a, b = A(i, n), B(i, n)
        o.append({1: f"\tr = (r.wxyz ^ v{a}) + v{b};", 2: f"\tr = r.wxyz * 3u + (v{a} ^ v{b});",
                  3: f"\tr = abs(-abs(r.wxyz - v{a}) + v{b});"}[k])
        if k == 3 and i % 8 == 3:
            o.append(f"\tr += vec4(uintBitsToFloat(floatBitsToUint(vec2(v{b}.x, -v{a}.y)) & 0x7fffffffu), 1.0, float(int(v{b}.z) & 3));")
    o.append("\tuvec4 o = uvec4(r); o ^= o >> 16u; o ^= o >> 8u;\n\tcolor = vec4(o & 255u) / 255.0;\n}")
    return "\n".join(o)

def pixel(k, n, x, y):
    s = [x + 1, y + 2, x + 3, y + 4]; q = s; v = []
    for i in range(n):
        q = [((a ^ (b << (i % 7) & M)) + K(i)) & M for a, b in zip(q[1:] + q[:1], s)]
        v.append([a & 4095 for a in q] if k == 3 else q)
    r = s
    for i in range(n):
        a, b = v[A(i, n)], v[B(i, n)]; w = r[3:] + r[:3]
        if k == 1: r = [((p ^ c) + d) & M for p, c, d in zip(w, a, b)]
        if k == 2: r = [(p * 3 + (c ^ d)) & M for p, c, d in zip(w, a, b)]
        if k == 3:
            r = [abs(d - abs(p - c)) for p, c, d in zip(w, a, b)]
            if i % 8 == 3: r = [r[0] + b[0], r[1] + a[1], r[2] + 1, r[3] + (b[2] & 3)]
    r = [o ^ o >> 16 for o in r]
    return [(o ^ o >> 8) & 255 for o in r]

k, n = int(sys.argv[2]), int(sys.argv[3])
if sys.argv[1] == "shader":
    print(shader(k, n))
else:
    d = open(sys.argv[4], "rb").read(); w, h = int(sys.argv[5]), int(sys.argv[6]); assert len(d) == w * h * 4
    bad = [(x, y) for y in range(0, h, 13) for x in range(0, w, 11)
           if [d[(y * w + x) * 4 + c] for c in (2, 1, 0, 3)] != pixel(k, n, x, y)]
    print(f"kind {k}, {n} vec4: {len(bad)} wrong pixels", bad[:1]); sys.exit(bool(bad))
