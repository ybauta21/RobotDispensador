import time
from typing import Literal

from fastapi import APIRouter
from pydantic import BaseModel

from dispensador import __version__

router = APIRouter(tags=["health"])

_INICIO = time.monotonic()


class Health(BaseModel):
    status: Literal["ok"]
    version: str
    uptime_s: float


@router.get("/health", response_model=Health)
def health() -> Health:
    """Liveness: responde 200 si la API está activa. No consulta las placas ESP32."""
    return Health(status="ok", version=__version__, uptime_s=round(time.monotonic() - _INICIO, 1))
