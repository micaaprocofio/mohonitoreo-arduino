"""
Cliente de Supabase para el backend de ingestión.

Equivalente en Python a `web/src/lib/supabase.ts` del frontend, pero usando la
service_role key en vez de la anon key. La service_role key BYPASSA Row Level
Security (RLS): por eso el lector serial puede insertar lecturas y registrar
dispositivos, cosa que la anon key del navegador no puede hacer.

NUNCA expongas esta key en el frontend ni la subas a Git.
"""
from __future__ import annotations  # permite "Client | None" en Python 3.9

from supabase import Client, create_client

from config import (
    SUPABASE_SERVICE_ROLE_KEY,
    SUPABASE_URL,
    validar_credenciales_supabase,
)

_cliente: Client | None = None


def get_supabase() -> Client:
    """
    Devuelve un cliente de Supabase reutilizable (singleton).
    Valida que las credenciales existan antes de crearlo.
    """
    global _cliente

    if _cliente is None:
        validar_credenciales_supabase()
        _cliente = create_client(SUPABASE_URL, SUPABASE_SERVICE_ROLE_KEY)

    return _cliente
