"""
Setup del ESP-32S para modo WiFi directo a Supabase.

Registra el dispositivo en la base de datos y genera el archivo
arduino/sistema_dht_wifi/wifi_config.h con los valores listos para copiar
al ESP-32.

Uso:
    python3 setup_wifi.py
"""
import os
import re
import secrets
import sys

from config import (
    SUPABASE_URL,
    SUPABASE_SERVICE_ROLE_KEY,
    WIFI_PASSWORD,
    WIFI_SSID,
    validar_credenciales_supabase,
)
from supabase_client import get_supabase

OUTPUT_PATH = os.path.join(
    os.path.dirname(__file__),
    "arduino", "sistema_dht_wifi", "wifi_config.h"
)

EXAMPLE_PATH = OUTPUT_PATH + ".example"


def obtener_usuario_por_cedula(cedula: str):
    sb = get_supabase()
    resp = (
        sb.table("usuarios")
        .select("id, cedula, nombre, rol")
        .eq("cedula", cedula)
        .limit(1)
        .execute()
    )
    return resp.data[0] if resp.data else None


def registrar_dispositivo(usuario_id: str, nombre: str, device_token: str):
    sb = get_supabase()
    (
        sb.table("dispositivos")
        .upsert(
            {"usuario_id": usuario_id, "nombre": nombre, "device_token": device_token},
            on_conflict="device_token",
            ignore_duplicates=True,
        )
        .execute()
    )


def obtener_wifi_desde_archivo_existente() -> tuple[str, str]:
    if not os.path.isfile(OUTPUT_PATH):
        return "", ""
    with open(OUTPUT_PATH, encoding="utf-8") as f:
        contenido = f.read()
    ssid_match = re.search(r'#define WIFI_SSID\s+"([^"]*)"', contenido)
    pass_match = re.search(r'#define WIFI_PASSWORD\s+"([^"]*)"', contenido)
    ssid = ssid_match.group(1) if ssid_match else ""
    password = pass_match.group(1) if pass_match else ""
    if ssid.startswith("COMPLETAR") or password.startswith("COMPLETAR"):
        return "", ""
    return ssid, password


def resolver_credenciales_wifi() -> tuple[str, str]:
    if WIFI_SSID and WIFI_PASSWORD:
        return WIFI_SSID, WIFI_PASSWORD
    ssid, password = obtener_wifi_desde_archivo_existente()
    if ssid and password:
        return ssid, password
    return "COMPLETAR-nombre-de-tu-red", "COMPLETAR-tu-contraseña-wifi"


def generar_wifi_config_h(usuario_id: str, device_token: str, wifi_ssid: str, wifi_password: str) -> str:
    return f"""\
/*
 * Generado automáticamente por setup_wifi.py — NO editar a mano.
 * Este archivo está en .gitignore y nunca se sube al repositorio.
 *
 * Para regenerarlo: python3 setup_wifi.py
 */

// ── WiFi ──────────────────────────────────────────────────────────────────────
#define WIFI_SSID     "{wifi_ssid}"
#define WIFI_PASSWORD "{wifi_password}"

// ── Supabase ──────────────────────────────────────────────────────────────────
#define SUPABASE_URL     "{SUPABASE_URL}"
#define SUPABASE_API_KEY "{SUPABASE_SERVICE_ROLE_KEY}"

// ── Dispositivo ───────────────────────────────────────────────────────────────
#define USUARIO_ID       "{usuario_id}"
// device_token registrado: {device_token}

// ── Pines del ESP-32S ─────────────────────────────────────────────────────────
// Cambiá estos valores si conectaste los sensores a otros pines GPIO.
#define PIN_DHT_TEMP  4    // GPIO del DHT11 de temperatura
#define PIN_DHT_HUM   15   // GPIO del DHT11 de humedad
"""


def main():
    print("==============================================")
    print("  SETUP ESP-32S — WiFi directo a Supabase")
    print("==============================================")
    print()

    validar_credenciales_supabase()

    cedula = input("Ingresá la cédula del dueño del dispositivo: ").strip()
    if not cedula:
        print("ERROR: la cédula no puede estar vacía.")
        sys.exit(1)

    usuario = obtener_usuario_por_cedula(cedula)
    if not usuario:
        print()
        print(f"ERROR: no existe un usuario con cédula {cedula}.")
        print("Primero creá la cuenta en la web y volvé a ejecutar este script.")
        sys.exit(1)

    usuario_id    = usuario["id"]
    nombre_usuario = usuario["nombre"]
    device_token  = "esp32_" + secrets.token_urlsafe(16)
    nombre_disp   = f"ESP-32 de {nombre_usuario}"

    registrar_dispositivo(usuario_id, nombre_disp, device_token)

    contenido = generar_wifi_config_h(usuario_id, device_token, *resolver_credenciales_wifi())

    with open(OUTPUT_PATH, "w", encoding="utf-8") as f:
        f.write(contenido)

    print()
    print("Dispositivo registrado:")
    print(f"  Usuario      : {nombre_usuario} (cédula {cedula})")
    print(f"  usuario_id   : {usuario_id}")
    print(f"  device_token : {device_token}")
    print()
    print(f"Archivo generado: {OUTPUT_PATH}")
    print()
    print("Próximos pasos:")
    if not WIFI_SSID or not WIFI_PASSWORD:
        print("  1. Completá WIFI_SSID y WIFI_PASSWORD en .env, o edita wifi_config.h")
    print("  2. Abrí sistema_dht_wifi.ino en Arduino IDE")
    print("  3. Seleccioná placa: ESP32 Dev Module (o ESP32S Dev Module)")
    print("  4. Cargá el sketch al ESP-32S por USB (obligatorio al cambiar de red)")
    print("  5. Abrí el Monitor Serie (115200 baud) para ver el diagnóstico WiFi")
    print("  6. Desconectá el USB — ya funciona solo por WiFi")
    print()
    print("Podés verificar las lecturas en:")
    print(f"  {SUPABASE_URL}/project/default/editor")


if __name__ == "__main__":
    main()
