import serial,time
s=serial.Serial(); s.port='COM4'; s.baudrate=115200; s.timeout=.3; s.dtr=False; s.rts=False; s.open()
def leer(seg,cada=2):
    t0=time.time(); u=-9
    while time.time()-t0<seg:
        l=s.readline().decode(errors='replace').strip()
        if l.startswith('#'): print(l)
        elif l and time.time()-u>cada: u=time.time(); print(l)
leer(22,3)
print('-- pausa'); s.write(b'p'); leer(20,3)
print('-- activar'); s.write(b'p'); leer(6,1)
