from fastapi.testclient import TestClient

from dispensador import __version__
from dispensador.api.main import app

client = TestClient(app)


def test_health_responde_ok():
    r = client.get("/health")

    assert r.status_code == 200
    body = r.json()
    assert body["status"] == "ok"
    assert body["version"] == __version__
    assert body["uptime_s"] >= 0
