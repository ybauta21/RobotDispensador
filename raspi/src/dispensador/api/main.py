from fastapi import FastAPI

from dispensador import __version__
from dispensador.api import health

app = FastAPI(title="RobotDispensador", version=__version__)
app.include_router(health.router)
