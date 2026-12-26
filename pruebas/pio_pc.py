# Los archivos en C de LovyanGFX no compilan con el C23 que usa gcc por defecto
Import("env")
env.Append(CFLAGS=["-std=gnu17"], LIBS=["SDL2"])
for lb in env.GetLibBuilders():
    lb.env.Append(CFLAGS=["-std=gnu17"])
