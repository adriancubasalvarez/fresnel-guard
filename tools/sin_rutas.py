# Quita del programa compilado la ruta de la carpeta del usuario
Import("env")
import os
casa = os.path.expanduser("~")
for ruta in (casa, casa.replace("\\", "/")):
    env.Append(CCFLAGS=["-fmacro-prefix-map=%s=home" % ruta])
