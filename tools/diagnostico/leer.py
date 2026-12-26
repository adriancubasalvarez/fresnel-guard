import serial,time
s=serial.Serial(); s.port='COM4'; s.baudrate=115200; s.timeout=1; s.dtr=False; s.rts=False; s.open()
t0=time.time(); d=[]
while time.time()-t0<35:
    l=s.readline().decode(errors='replace').strip()
    if l.startswith('#'): print('%.1f'%(time.time()-t0),l)
    elif l: d.append((time.time()-t0,l))
print(len(d),'lineas')
for t,x in d[::max(1,len(d)//14)]: print('%.1f'%t,x)
