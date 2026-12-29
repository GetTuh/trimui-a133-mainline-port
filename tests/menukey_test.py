# vp.py: helper test with two virtual devices (a pad and a volume key), no game running
import evdev,time,subprocess,threading
from evdev import UInput,ecodes as e
pad=UInput({e.EV_KEY:[e.BTN_MODE,e.BTN_START,e.BTN_SOUTH],e.EV_ABS:[(e.ABS_X,evdev.AbsInfo(0,-100,100,0,0,0))]},name='test pad'); vol=UInput({e.EV_KEY:[e.KEY_F20]},name='test vol'); time.sleep(.5)
p=subprocess.Popen(['tsp-menukey','42','59']); time.sleep(1)
d=[x for x in map(evdev.InputDevice,evdev.list_devices()) if x.name=='tsp-menukey'][0]; n=[0]
def rd():
    for ev in d.read_loop():
        if ev.type==1 and ev.code==59 and ev.value==1: n[0]+=1
threading.Thread(target=rd,daemon=True).start()
def k(u,c,v): u.write(1,c,v); u.syn()
def t(name,want,f):
    a=n[0]; f(); time.sleep(.6); print('ok  ' if n[0]-a==want else 'BAD ',name,n[0]-a,flush=True)
M=e.BTN_MODE
def tap(): k(pad,M,1); time.sleep(.1); k(pad,M,0)
def combo(u,c,o):
    def f():
        k(pad,M,1); time.sleep(.1); k(u,c,1); time.sleep(.05); 
        if o: k(pad,M,0); time.sleep(.05); k(u,c,0)
        else: k(u,c,0); time.sleep(.05); k(pad,M,0)
    return f
def long(): k(pad,M,1); time.sleep(1); k(pad,M,0)
def stick():
    k(pad,M,1)
    for i in range(20): pad.write(3,0,i*4); pad.syn(); time.sleep(.005)
    k(pad,M,0)
t('short press',1,tap); t('again',1,tap); t('Menu + Start',0,combo(pad,e.BTN_START,0)); t('Menu + Start, Menu released first',0,combo(pad,e.BTN_START,1))
t('Menu + volume key of another device',0,combo(vol,e.KEY_F20,0)); t('held for 1 s',0,long); t('stick moved meanwhile',1,stick); t('Start alone',0,lambda:(k(pad,e.BTN_START,1),k(pad,e.BTN_START,0)))
pad2=UInput({e.EV_KEY:[M]},name='test pad 2'); time.sleep(1.2); t('pad connected later',1,lambda:(k(pad2,M,1),time.sleep(.1),k(pad2,M,0))); pad2.close(); time.sleep(1); t('after it was unplugged',1,tap)
p.kill()
