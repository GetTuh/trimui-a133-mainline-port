import re,sys
f=256/696e3; ev=[]
for l in open(sys.argv[1]):
    m=re.match(r'\[(\d+)\] : (.*)',l)
    if m: ev.append((int(m[1])*f,m[2]))
ev.sort(key=lambda x:x[0]); t0=ev[len(ev)//3][0]
ctx=None;run=None
for t,e in ev:
    if t<t0 or t>t0+float(sys.argv[2]): continue
    s=None
    a=re.match(r'UFO Checks for FWCtx (\w+) @ (\d+)',e)
    if a: ctx=(a[1][-3:],a[2]); continue
    a=re.search(r'PR-Check: \[0x(\w+)\] is 0x(\w+) requires >= 0x(\w+)',e)
    if a and ctx[0]=='000': s='   G check @%s %s has %s needs %s %s'%(ctx[1],a[1][-5:],a[2][-3:],a[3][-3:],'WAIT' if int(a[2],16)<int(a[3],16) else '')
    elif a and int(a[2],16)<int(a[3],16): s='            F check @%s %s has %s needs %s WAIT'%(ctx[1],a[1][-5:],a[2][-3:],a[3][-3:])
    a=re.match(r'Kick TA: FWCtx \S+ @ (\d+), RTD (\w+)',e)
    if a: s='G START @%s rt %s'%(a[1],a[2][-5:])
    a=re.match(r'Kick 3D: FWCtx \S+ @ (\d+), RTD (\w+)',e)
    if a: s='            F START @%s rt %s'%(a[1],a[2][-5:])
    if e.startswith('TA finished'): s='G END'
    if re.match('3D.*finished, HWRT',e): s='            F END'
    if 'Cmd=0x2abc0075' in e: s='                              kick both'
    elif 'Cmd=0x2abc0065' in e: s='                              kick'
    a=re.match(r'cCCB Woff update = (\d+), DM = (\d)',e)
    if a: s='                              woff DM%s %s'%(a[2],a[1])
    if s: print('%7.3f %s'%(t-t0,s))
