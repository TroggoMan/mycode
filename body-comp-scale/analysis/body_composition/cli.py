"""Command-line companion app.

    python -m body_composition.cli record --file scan.json --height 178 \\
        --male --tags post_workout,rested

    python -m body_composition.cli trend --field body_fat_pct

`scan.json` is the JSON payload the firmware broadcasts over BLE/serial
(see firmware/src/main.cpp `runFullScan`): weight_kg + a list of segments,
each with a list of {hz, r, x} points.
"""
from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

from .cole import fit_cole_r0_rinf
from .equations import estimate_body_composition
from .ema import ema_series
from .storage import MeasurementStore

DEFAULT_DB = str(Path.home() / ".body_comp_scale.db")


def _load_payload(args) -> dict:
    if args.file:
        return json.loads(Path(args.file).read_text())
    return json.loads(sys.stdin.read())


def cmd_record(args):
    payload = _load_payload(args)
    weight_kg = payload["weight_kg"]
    segments = {s["name"]: s["points"] for s in payload["segments"]}

    whole_body = segments.get("WHOLE_BODY")
    if not whole_body:
        print("payload missing WHOLE_BODY segment", file=sys.stderr)
        sys.exit(1)

    freqs = [p["hz"] for p in whole_body]
    r_vals = [p["r"] for p in whole_body]
    x_vals = [p["x"] for p in whole_body]

    fit = fit_cole_r0_rinf(freqs, r_vals, x_vals)

    # Xc near 50kHz, closest to what the default FFM equation was derived against.
    closest = min(whole_body, key=lambda p: abs(p["hz"] - 50000))
    estimate = estimate_body_composition(
        height_cm=args.height, weight_kg=weight_kg, is_male=args.male,
        r0_ohm=fit.r0_ohm, rinf_ohm=fit.rinf_ohm, xc_ohm=closest["x"],
    )

    store = MeasurementStore(args.db)
    tags = args.tags.split(",") if args.tags else None
    row_id = store.insert(
        weight_kg=weight_kg, raw_segments=segments,
        r0_ohm=fit.r0_ohm, rinf_ohm=fit.rinf_ohm,
        body_fat_pct=estimate.body_fat_pct, ffm_kg=estimate.ffm_kg,
        hydration_ratio=estimate.hydration_ratio, tags=tags,
    )
    store.close()

    print(f"saved measurement #{row_id}")
    print(f"  weight: {weight_kg:.1f} kg")
    print(f"  body fat: {estimate.body_fat_pct:.1f}%  (FFM {estimate.ffm_kg:.1f} kg)")
    print(f"  hydration ratio (ECW/TBW, relative): {estimate.hydration_ratio:.4f}")


def cmd_trend(args):
    store = MeasurementStore(args.db)
    rows = store.all()
    store.close()

    values = [getattr(r, args.field) for r in rows if getattr(r, args.field) is not None]
    if not values:
        print(f"no data for field '{args.field}'")
        return

    smoothed = ema_series(values)
    for r, s in zip([r for r in rows if getattr(r, args.field) is not None], smoothed):
        raw = getattr(r, args.field)
        tag_str = f" [{','.join(r.tags)}]" if r.tags else ""
        print(f"{r.taken_at}  raw={raw:.2f}  ema={s:.2f}{tag_str}")


def main():
    parser = argparse.ArgumentParser(description="Body composition scale companion CLI")
    parser.add_argument("--db", default=DEFAULT_DB)
    sub = parser.add_subparsers(dest="command", required=True)

    p_record = sub.add_parser("record", help="ingest a scan payload and store the estimate")
    p_record.add_argument("--file", help="path to JSON payload (defaults to stdin)")
    p_record.add_argument("--height", type=float, required=True, help="height in cm")
    p_record.add_argument("--male", action="store_true")
    p_record.add_argument("--tags", help="comma-separated tags, e.g. post_workout,rested")
    p_record.set_defaults(func=cmd_record)

    p_trend = sub.add_parser("trend", help="print raw + EMA-smoothed trend for a field")
    p_trend.add_argument("--field", default="body_fat_pct",
                          choices=["body_fat_pct", "ffm_kg", "hydration_ratio", "weight_kg"])
    p_trend.set_defaults(func=cmd_trend)

    args = parser.parse_args()
    args.func(args)


if __name__ == "__main__":
    main()
