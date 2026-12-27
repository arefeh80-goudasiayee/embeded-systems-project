from __future__ import annotations

import sqlite3
from contextlib import contextmanager
from datetime import datetime, timezone
from pathlib import Path
from typing import Literal

from fastapi import FastAPI, HTTPException, Query
from fastapi.responses import FileResponse
from pydantic import BaseModel, Field

ROOT = Path(__file__).resolve().parent
DATA_DIR = ROOT / "data"
DB_PATH = DATA_DIR / "vitals.db"
STATIC_DIR = ROOT / "static"

app = FastAPI(title="Vital Monitor", version="0.1.0")


class ReadingIn(BaseModel):
    patient_id: str = Field(default="P001", min_length=1, max_length=24)
    recorded_at: datetime | None = None
    temperature_c: float = Field(ge=-20, le=80)
    heart_rate: int = Field(ge=0, le=300)
    spo2_percent: int = Field(ge=0, le=100)
    respiration_bpm: int = Field(ge=0, le=100)
    status: Literal["NORMAL", "WARNING", "CRITICAL", "SENSOR_ERROR"]


class DashboardSettings(BaseModel):
    refresh_seconds: int = Field(default=1, ge=1, le=30)
    history_limit: int = Field(default=100, ge=20, le=1000)
    chart_metric: Literal["heart_rate", "temperature_c", "spo2_percent", "respiration_bpm"] = "heart_rate"
    sound_enabled: bool = False


@contextmanager
def connect():
    DATA_DIR.mkdir(parents=True, exist_ok=True)
    db = sqlite3.connect(DB_PATH)
    db.row_factory = sqlite3.Row
    try:
        with db:
            yield db
    finally:
        db.close()


def initialize_db() -> None:
    with connect() as db:
        db.execute("CREATE TABLE IF NOT EXISTS dashboard_settings (id INTEGER PRIMARY KEY, value TEXT NOT NULL)")
        db.execute(
            """CREATE TABLE IF NOT EXISTS readings (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                patient_id TEXT NOT NULL,
                recorded_at TEXT NOT NULL,
                temperature_c REAL NOT NULL,
                heart_rate INTEGER NOT NULL,
                spo2_percent INTEGER NOT NULL,
                respiration_bpm INTEGER NOT NULL,
                status TEXT NOT NULL
            )"""
        )
        db.execute(
            "CREATE INDEX IF NOT EXISTS idx_readings_time "
            "ON readings(recorded_at DESC)"
        )


@app.on_event("startup")
def on_startup() -> None:
    initialize_db()


@app.get("/", include_in_schema=False)
def dashboard() -> FileResponse:
    return FileResponse(STATIC_DIR / "index.html")


@app.get("/health")
def health() -> dict[str, str]:
    return {"status": "ok"}


@app.get("/api/settings", response_model=DashboardSettings)
def get_settings() -> DashboardSettings:
    with connect() as db:
        db.execute("CREATE TABLE IF NOT EXISTS dashboard_settings (id INTEGER PRIMARY KEY, value TEXT NOT NULL)")
        row = db.execute("SELECT value FROM dashboard_settings WHERE id = 1").fetchone()
    return DashboardSettings.model_validate_json(row["value"]) if row else DashboardSettings()


@app.put("/api/settings", response_model=DashboardSettings)
def save_settings(settings: DashboardSettings) -> DashboardSettings:
    with connect() as db:
        db.execute("CREATE TABLE IF NOT EXISTS dashboard_settings (id INTEGER PRIMARY KEY, value TEXT NOT NULL)")
        db.execute("INSERT INTO dashboard_settings (id, value) VALUES (1, ?) "
                   "ON CONFLICT(id) DO UPDATE SET value = excluded.value", (settings.model_dump_json(),))
    return settings


@app.post("/api/readings", status_code=201)
def add_reading(reading: ReadingIn) -> dict[str, int | str]:
    timestamp = reading.recorded_at or datetime.now(timezone.utc)
    if timestamp.tzinfo is None:
        timestamp = timestamp.replace(tzinfo=timezone.utc)
    with connect() as db:
        cursor = db.execute(
            """INSERT INTO readings
               (patient_id, recorded_at, temperature_c, heart_rate,
                spo2_percent, respiration_bpm, status)
               VALUES (?, ?, ?, ?, ?, ?, ?)""",
            (
                reading.patient_id,
                timestamp.astimezone(timezone.utc).isoformat(timespec="seconds"),
                reading.temperature_c,
                reading.heart_rate,
                reading.spo2_percent,
                reading.respiration_bpm,
                reading.status,
            ),
        )
        return {"id": int(cursor.lastrowid), "status": "stored"}


@app.get("/api/readings")
def list_readings(limit: int = Query(default=100, ge=1, le=1000)) -> list[dict]:
    with connect() as db:
        rows = db.execute(
            "SELECT * FROM readings ORDER BY id DESC LIMIT ?", (limit,)
        ).fetchall()
    return [dict(row) for row in rows]


@app.get("/api/latest")
def latest_reading() -> dict | None:
    with connect() as db:
        row = db.execute("SELECT * FROM readings ORDER BY id DESC LIMIT 1").fetchone()
    return dict(row) if row else None


@app.delete("/api/readings")
def clear_readings() -> dict[str, int]:
    """Clear local demo data. This endpoint is intended for localhost only."""
    with connect() as db:
        cursor = db.execute("DELETE FROM readings")
        db.execute("DELETE FROM sqlite_sequence WHERE name='readings'")
    return {"deleted": cursor.rowcount}


if __name__ == "__main__":
    import uvicorn

    # Bind only to this computer. Do not expose this prototype to the internet.
    uvicorn.run(app, host="127.0.0.1", port=8000)
