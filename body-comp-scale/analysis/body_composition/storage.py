"""SQLite storage for measurements: raw impedance sweeps, derived estimates,
and free-text tags, per docs/algorithms.md's "trend tagging" design.
"""
from __future__ import annotations

import json
import sqlite3
from dataclasses import dataclass
from datetime import datetime
from typing import List, Optional


SCHEMA = """
CREATE TABLE IF NOT EXISTS measurements (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    taken_at TEXT NOT NULL,
    weight_kg REAL NOT NULL,
    raw_segments_json TEXT NOT NULL,   -- firmware payload: per-segment (freq, R, X) points
    r0_ohm REAL,
    rinf_ohm REAL,
    body_fat_pct REAL,
    ffm_kg REAL,
    hydration_ratio REAL,
    tags TEXT                          -- comma-separated free text, e.g. "post_workout,high_sodium"
);
"""


@dataclass
class Measurement:
    id: int
    taken_at: str
    weight_kg: float
    raw_segments: dict
    r0_ohm: Optional[float]
    rinf_ohm: Optional[float]
    body_fat_pct: Optional[float]
    ffm_kg: Optional[float]
    hydration_ratio: Optional[float]
    tags: List[str]


class MeasurementStore:
    def __init__(self, db_path: str):
        self.conn = sqlite3.connect(db_path)
        self.conn.execute(SCHEMA)
        self.conn.commit()

    def close(self):
        self.conn.close()

    def insert(self, weight_kg: float, raw_segments: dict,
               r0_ohm: Optional[float] = None, rinf_ohm: Optional[float] = None,
               body_fat_pct: Optional[float] = None, ffm_kg: Optional[float] = None,
               hydration_ratio: Optional[float] = None,
               tags: Optional[List[str]] = None, taken_at: Optional[str] = None) -> int:
        cur = self.conn.execute(
            """INSERT INTO measurements
               (taken_at, weight_kg, raw_segments_json, r0_ohm, rinf_ohm,
                body_fat_pct, ffm_kg, hydration_ratio, tags)
               VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)""",
            (
                taken_at or datetime.utcnow().isoformat(),
                weight_kg,
                json.dumps(raw_segments),
                r0_ohm, rinf_ohm, body_fat_pct, ffm_kg, hydration_ratio,
                ",".join(tags) if tags else None,
            ),
        )
        self.conn.commit()
        return cur.lastrowid

    def all(self, order: str = "ASC") -> List[Measurement]:
        order = "ASC" if order.upper() != "DESC" else "DESC"
        rows = self.conn.execute(
            f"SELECT id, taken_at, weight_kg, raw_segments_json, r0_ohm, rinf_ohm, "
            f"body_fat_pct, ffm_kg, hydration_ratio, tags FROM measurements "
            f"ORDER BY taken_at {order}"
        ).fetchall()
        return [
            Measurement(
                id=r[0], taken_at=r[1], weight_kg=r[2], raw_segments=json.loads(r[3]),
                r0_ohm=r[4], rinf_ohm=r[5], body_fat_pct=r[6], ffm_kg=r[7],
                hydration_ratio=r[8], tags=(r[9].split(",") if r[9] else []),
            )
            for r in rows
        ]

    def filter_by_tag(self, tag: str) -> List[Measurement]:
        return [m for m in self.all() if tag in m.tags]
