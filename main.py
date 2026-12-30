"""Auth Login & Protect — FastAPI + Supabase Auth.

Run with:  python main.py
"""

import os
from contextlib import asynccontextmanager

import uvicorn
from fastapi import FastAPI

from supabase_client import check_connection


@asynccontextmanager
async def lifespan(app: FastAPI):
    check_connection()
    print("Server running and connected to Supabase")
    yield


app = FastAPI(title="Auth Login & Protect", lifespan=lifespan)


if __name__ == "__main__":
    uvicorn.run("main:app", host="127.0.0.1", port=int(os.getenv("PORT", "3000")), reload=True)
