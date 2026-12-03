"""Validate byte and timing evidence shared by the RAM-store comparisons."""

import math

CORPORA=("zeros","uniform","motifs","numeric","text","noise")
CORPUS_BYTES=4*1024*1024
MAX_IMAGE_BYTES=5*1024*1024


def positive(value):
    return type(value) in (int,float) and math.isfinite(value) and value>0


def validate_transaction(row,encoded_bytes=None,*,historical_raw=False):
    if not isinstance(row,dict):
        raise RuntimeError("RAM-object report must be an object")
    logical=row.get("logical_bytes")
    physical=row.get("physical_bytes")
    payload=row.get("active_payload_bytes",logical if historical_raw else None)
    if any(type(value) is not int for value in (logical,physical,payload)) or \
            logical!=CORPUS_BYTES or not 0<physical<=MAX_IMAGE_BYTES or not 0<=payload<=logical:
        raise RuntimeError("RAM-object corpus/physical/payload bounds")
    if not all(positive(row.get(key)) for key in ("write_ms","read_verify_ms","reopen_verify_ms")):
        raise RuntimeError("RAM-object timing fields")
    if encoded_bytes is not None and physical!=encoded_bytes:
        raise RuntimeError(f"Timed image geometry differs from byte-verified image ({physical} versus {encoded_bytes} bytes)")
    if "active_payload_bytes" not in row:
        return {**row,"active_payload_bytes":payload}
    return row
