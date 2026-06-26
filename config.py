"""
Configuración central del backend de ingestión (Arduino -> Supabase).

Lee las credenciales y los parámetros del puerto serial desde un archivo .env
en la raíz del repositorio. Reemplaza al antiguo `web/config.py`, que dependía
de una conexión directa a PostgreSQL (psycopg2). Ahora hablamos con Supabase por
HTTPS usando la service_role key, igual que el frontend usa la anon key.

Variables esperadas en .env (ver .env.example):
    SUPABASE_URL                 https://<project-ref>.supabase.co
    SUPABASE_SERVICE_ROLE_KEY    service_role key (bypassa RLS) — ¡secreta!
    SERIAL_PORT                  Puerto del Arduino (ej. COM5 en Windows,
                                 /dev/ttyUSB0 en Linux, /dev/cu.usbmodem* en Mac)
    SERIAL_BAUDRATE              Velocidad del puerto serial (default 9600)
"""
import os

from dotenv import load_dotenv

# Carga .env desde la raíz del repo (junto a este archivo).
load_dotenv(os.path.join(os.path.dirname(__file__), ".env"))

SUPABASE_URL = os.getenv("SUPABASE_URL", "").strip()
SUPABASE_SERVICE_ROLE_KEY = os.getenv("SUPABASE_SERVICE_ROLE_KEY", "").strip()

SERIAL_PORT = os.getenv("SERIAL_PORT", "COM5").strip()
SERIAL_BAUDRATE = int(os.getenv("SERIAL_BAUDRATE", "9600"))

WIFI_SSID = os.getenv("WIFI_SSID", "").strip()
WIFI_PASSWORD = os.getenv("WIFI_PASSWORD", "").strip()


def validar_credenciales_supabase():
    """
    Falla temprano y con un mensaje claro si faltan las credenciales de Supabase.
    Llamar antes de cualquier operación contra la base.
    """
    faltantes = []
    if not SUPABASE_URL:
        faltantes.append("SUPABASE_URL")
    if not SUPABASE_SERVICE_ROLE_KEY:
        faltantes.append("SUPABASE_SERVICE_ROLE_KEY")

    if faltantes:
        raise SystemExit(
            "Faltan variables en .env: " + ", ".join(faltantes) + "\n"
            "Copiá .env.example a .env y completá los valores.\n"
            "La service_role key está en: "
            "Supabase dashboard -> Project Settings -> API -> service_role."
        )
