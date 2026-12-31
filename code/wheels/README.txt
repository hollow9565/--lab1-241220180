wheels/ is intentionally empty: the API service depends only on the Python 3.12
standard library (http.server, sqlite3, hashlib, secrets, json, ...), so offline
image builds need no third-party wheels.
