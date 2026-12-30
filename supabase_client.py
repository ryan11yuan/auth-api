"""Supabase client, built once from environment variables and shared by the app."""

import os

import httpx
from dotenv import load_dotenv
from supabase import Client, create_client

load_dotenv()

SUPABASE_URL = os.getenv("SUPABASE_URL")
SUPABASE_KEY = os.getenv("SUPABASE_KEY")

if not SUPABASE_URL or not SUPABASE_KEY:
    raise RuntimeError(
        "SUPABASE_URL and SUPABASE_KEY must be set. Copy .env.example to .env and fill them in."
    )

supabase: Client = create_client(SUPABASE_URL, SUPABASE_KEY)


def check_connection() -> None:
    """Ping Supabase Auth's health endpoint; raise if the URL or key is wrong.

    create_client() makes no network call, so without this the server would
    claim to be connected even with a typo in .env.
    """
    resp = httpx.get(
        f"{SUPABASE_URL}/auth/v1/health",
        headers={"apikey": SUPABASE_KEY},
        timeout=10,
    )
    resp.raise_for_status()
