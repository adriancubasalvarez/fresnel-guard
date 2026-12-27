"""Prepara docs/firmware/ para el instalador web (ESP Web Tools).

Compila el receptor y los emisores y escribe un manifest por programa. El
navegador reconoce el chip y elige la versión del emisor. Las piezas van por
separado para no pisar la partición «nvs», donde están los ajustes.

Requisitos: PlatformIO (pio) y esptool (python -m pip install esptool).
"""
import json
import re
import subprocess
import sys
from pathlib import Path

RAIZ = Path(__file__).resolve().parent.parent
SALIDA = RAIZ / "docs" / "firmware"
BOOT_APP0 = Path.home() / ".platformio/packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin"
NVS = (0x9000, 0xE000)      # igual en todas las tablas de particiones

# entorno: (chip de esptool, familia de ESP Web Tools, arranque, flash, frecuencia)
ESP32 = ("esp32", "ESP32", 0x1000, "4MB", "40m")
S3 = ("esp32s3", "ESP32-S3", 0x0, "4MB", "80m")
C3 = ("esp32c3", "ESP32-C3", 0x0, "4MB", "80m")
PROGRAMAS = {
    "receptor": ("Fresnel Guard - Freenove", {"receptor": ("esp32s3", "ESP32-S3", 0x0, "16MB", "80m")}),
    "receptor_cyd": ("Fresnel Guard - CYD Freenove", {"receptor_cyd_freenove": ESP32}),
    "emisor": ("Fresnel Guard - Emisor / Transmitter", {"emisor_esp32": ESP32, "emisor_s3": S3, "emisor_c3": C3}),
    "emisor2": ("Fresnel Guard - Emisor 2 / Transmitter 2", {"emisor2_esp32": ESP32, "emisor2_s3": S3, "emisor2_c3": C3}),
}


def main():
    version = re.search(r'VERSION "([^"]+)"', (RAIZ / "include/version.h").read_text(encoding="utf-8")).group(1)
    entornos = [e for _, placas in PROGRAMAS.values() for e in placas]
    subprocess.run(["pio", "run"] + [x for e in entornos for x in ("-e", e)], check=True, cwd=RAIZ, stdout=subprocess.DEVNULL)
    SALIDA.mkdir(parents=True, exist_ok=True)
    for programa, (nombre, placas) in PROGRAMAS.items():
        builds = []
        for entorno, (chip, familia, arranque, tam, frec) in placas.items():
            build = RAIZ / ".pio/build" / entorno
            partes = []
            for pieza, pos, origen in [("arranque", arranque, build / "bootloader.bin"), ("particiones", 0x8000, build / "partitions.bin"),
                                       ("otadata", 0xE000, BOOT_APP0), ("programa", 0x10000, build / "firmware.bin")]:
                destino = SALIDA / f"{entorno}-{pieza}.bin"
                if pieza == "arranque":
                    # escribe en la cabecera el modo, la velocidad y el tamaño de la flash
                    subprocess.run([sys.executable, "-m", "esptool", "--chip", chip, "merge-bin", "-o", destino, "--flash-mode", "dio",
                                    "--flash-freq", frec, "--flash-size", tam, "--target-offset", hex(arranque), hex(arranque), origen],
                                   check=True, stdout=subprocess.DEVNULL)
                else:
                    destino.write_bytes(origen.read_bytes())
                fin = pos + destino.stat().st_size
                assert fin <= NVS[0] or pos >= NVS[1], f"{destino.name} pisa los ajustes"
                partes.append({"path": destino.name, "offset": pos})
            builds.append({"chipFamily": familia, "parts": partes})
            print(f"{entorno}: {sum((SALIDA / p['path']).stat().st_size for p in partes) // 1024} KB")
        manifest = {"name": nombre, "version": version, "new_install_prompt_erase": True, "new_install_improv_wait_time": 0, "builds": builds}
        (SALIDA / f"manifest-{programa}.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")


main()
