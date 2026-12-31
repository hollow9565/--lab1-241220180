"""HTTP entry point for the lab5 common API (project: events)."""

import hmac
import json
import math
import os
import re
import sys
import traceback
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qsl, unquote, urlsplit

from app.db import Database
from app.services import (
    AccountService,
    ApiError,
    PROJECT,
    SUPPORTED_ROLES,
    TicketTypeService,
)

USERNAME_RE = re.compile(r"[a-z][a-z0-9_.-]{2,31}")
ACCOUNT_ID_RE = re.compile(r"[A-Za-z0-9][A-Za-z0-9_-]{0,63}")


def _is_text(value, minimum, maximum):
    return (
        isinstance(value, str)
        and minimum <= len(value) <= maximum
        and not any(0xD800 <= ord(ch) <= 0xDFFF for ch in value)
    )


def _username(value):
    if not isinstance(value, str) or USERNAME_RE.fullmatch(value) is None:
        raise ApiError(422, "INVALID_REQUEST", "username is invalid")
    return value


def _password(value):
    if not _is_text(value, 8, 128):
        raise ApiError(422, "INVALID_REQUEST", "password must contain 8 to 128 characters")
    return value


def _display_name(value):
    if not _is_text(value, 1, 80):
        raise ApiError(422, "INVALID_REQUEST", "displayName is invalid")
    if not any(ch != " " for ch in value):
        raise ApiError(422, "INVALID_REQUEST", "displayName cannot be blank")
    if any(ord(ch) < 0x20 or ord(ch) == 0x7F for ch in value):
        raise ApiError(422, "INVALID_REQUEST", "displayName contains a control character")
    return value


def _parse_credentials(obj, allow_display_name):
    if not isinstance(obj, dict):
        raise ApiError(422, "INVALID_REQUEST", "request body must be an object")
    allowed = {"username", "password"}
    if allow_display_name:
        allowed.add("displayName")
    if set(obj) - allowed:
        raise ApiError(422, "INVALID_REQUEST", "unknown request field")
    if "username" not in obj or "password" not in obj:
        raise ApiError(422, "INVALID_REQUEST", "username and password are required")
    username = _username(obj["username"])
    password = _password(obj["password"])
    display_name = None
    if allow_display_name and "displayName" in obj:
        display_name = _display_name(obj["displayName"])
    return username, password, display_name


def _parse_access(obj):
    if not isinstance(obj, dict):
        raise ApiError(422, "INVALID_REQUEST", "request body must be an object")
    if set(obj) != {"role", "status"}:
        raise ApiError(422, "INVALID_REQUEST", "role and status are required")
    role = obj["role"]
    status = obj["status"]
    if not isinstance(role, str) or role not in SUPPORTED_ROLES:
        raise ApiError(422, "INVALID_REQUEST", "unsupported role")
    if status not in ("active", "disabled"):
        raise ApiError(422, "INVALID_REQUEST", "unsupported account status")
    return role, status


def _parse_value(obj):
    if not isinstance(obj, dict):
        raise ApiError(422, "INVALID_REQUEST", "request body must be an object")
    if set(obj) != {"value"}:
        raise ApiError(422, "INVALID_REQUEST", "request body must contain exactly value")
    value = obj["value"]
    if isinstance(value, bool) or not isinstance(value, (int, float)):
        raise ApiError(422, "INVALID_REQUEST", "value must be an integer")
    if isinstance(value, float):
        if not math.isfinite(value) or not value.is_integer():
            raise ApiError(422, "INVALID_REQUEST", "value must be an integer")
        value = int(value)
    if value < 0 or value > 1000000:
        raise ApiError(422, "INVALID_REQUEST", "value is out of range")
    return value


def _reject_duplicate_keys(pairs):
    obj = {}
    for key, value in pairs:
        if key in obj:
            raise ValueError("duplicate JSON object key")
        obj[key] = value
    return obj


def _reject_constant(_value):
    raise ValueError("non-standard JSON constant")


class ServerState:
    def __init__(self, data_dir, bootstrap_token):
        self.db = None
        self.db_error = None
        self.bootstrap_token = bootstrap_token or ""
        try:
            self.db = Database(data_dir)
        except Exception as exc:  # serve 503 when the data volume is unavailable
            self.db_error = str(exc)
            print("database initialization failed: %s" % exc, file=sys.stderr, flush=True)
        self.accounts = AccountService(self.db) if self.db is not None else None
        self.items = TicketTypeService(self.db) if self.db is not None else None

    def require_db(self):
        if self.db is None:
            raise ApiError(503, "NOT_READY", "storage is not ready")
        return self.db

    def initialized(self):
        return bool(self.require_db().is_initialized())


class Handler(BaseHTTPRequestHandler):
    server_version = "Lab5HTTP/1.0"
    protocol_version = "HTTP/1.1"

    @property
    def state(self):
        return self.server.state

    def log_message(self, fmt, *args):
        sys.stderr.write("%s - %s\n" % (self.address_string(), fmt % args))

    def do_GET(self):
        self._dispatch("GET")

    def do_POST(self):
        self._dispatch("POST")

    def do_PUT(self):
        self._dispatch("PUT")

    def do_PATCH(self):
        self._dispatch("PATCH")

    def do_DELETE(self):
        self._dispatch("DELETE")

    def _dispatch(self, method):
        self._body_consumed = False
        try:
            self._route(method)
        except ApiError as error:
            self._send_error(error)
        except (BrokenPipeError, ConnectionResetError):
            pass
        except Exception:
            traceback.print_exc()
            self._send_error(ApiError(500, "INTERNAL_ERROR", "internal server error"))

    # ---------- request helpers ----------

    def _header_token(self):
        value = self.headers.get("Authorization")
        if not value:
            return None
        parts = value.split()
        if len(parts) != 2 or parts[0].lower() != "bearer":
            return None
        return parts[1]

    def _authenticate(self):
        return self.state.accounts.authenticate(self._header_token())

    def _raw_body(self):
        self._body_consumed = True
        transfer = (self.headers.get("Transfer-Encoding") or "").lower()
        if "chunked" in transfer:
            chunks = []
            while True:
                line = self.rfile.readline(65536)
                if not line:
                    raise ApiError(400, "INVALID_JSON", "incomplete chunked body")
                line = line.strip()
                if not line:
                    continue
                try:
                    size = int(line.split(b";", 1)[0], 16)
                except ValueError:
                    raise ApiError(400, "INVALID_JSON", "invalid chunk size")
                if size == 0:
                    while True:
                        trailer = self.rfile.readline(65536)
                        if trailer in (b"\r\n", b"\n", b""):
                            break
                    break
                chunk = self.rfile.read(size)
                if len(chunk) != size:
                    raise ApiError(400, "INVALID_JSON", "incomplete chunked body")
                self.rfile.read(2)
                chunks.append(chunk)
            return b"".join(chunks)
        length_header = self.headers.get("Content-Length")
        if length_header is None:
            return b""
        try:
            length = int(length_header)
        except ValueError:
            raise ApiError(400, "INVALID_JSON", "invalid Content-Length")
        if length < 0:
            raise ApiError(400, "INVALID_JSON", "invalid Content-Length")
        body = self.rfile.read(length)
        if len(body) != length:
            raise ApiError(400, "INVALID_JSON", "incomplete request body")
        return body

    def _read_json(self):
        content_type = self.headers.get("Content-Type") or ""
        media_type = content_type.split(";", 1)[0].strip().lower()
        if media_type != "application/json":
            raise ApiError(415, "UNSUPPORTED_MEDIA_TYPE",
                           "Content-Type must be application/json")
        raw = self._raw_body()
        if not raw:
            raise ApiError(400, "INVALID_JSON", "request body is empty")
        try:
            text = raw.decode("utf-8")
        except UnicodeDecodeError:
            raise ApiError(400, "INVALID_JSON", "request body is not UTF-8")
        try:
            obj = json.loads(
                text,
                object_pairs_hook=_reject_duplicate_keys,
                parse_constant=_reject_constant,
            )
        except (ValueError, RecursionError):
            raise ApiError(400, "INVALID_JSON", "request body is not valid JSON")
        if not isinstance(obj, dict):
            raise ApiError(422, "INVALID_REQUEST", "JSON body must be an object")
        return obj

    def _query(self):
        raw = urlsplit(self.path).query
        return parse_qsl(raw, keep_blank_values=True, strict_parsing=False)

    def _query_params(self, allowed, required=()):
        pairs = self._query()
        keys = [key for key, _ in pairs]
        if len(keys) != len(set(keys)):
            raise ApiError(422, "INVALID_REQUEST", "duplicate query parameter")
        if any(key not in allowed for key in keys):
            raise ApiError(422, "INVALID_REQUEST", "unknown query parameter")
        for key in required:
            if key not in keys:
                raise ApiError(422, "INVALID_REQUEST", "missing required query parameter")
        return {key: value for key, value in pairs}

    @staticmethod
    def _item_id(value, required=True):
        if value is None:
            if required:
                raise ApiError(422, "INVALID_REQUEST", "missing id")
            return None
        if not isinstance(value, str) or not ACCOUNT_ID_RE.fullmatch(value):
            raise ApiError(422, "INVALID_REQUEST", "invalid id")
        return value

    # ---------- response helpers ----------

    def _close_if_body_unread(self):
        if getattr(self, "_body_consumed", False):
            return False
        transfer = (self.headers.get("Transfer-Encoding") or "").lower()
        length = (self.headers.get("Content-Length") or "").strip()
        if "chunked" in transfer or (length and length != "0"):
            self.close_connection = True
            return True
        return False

    def _send_json(self, status, obj, headers=None):
        close = self._close_if_body_unread()
        data = json.dumps(obj, ensure_ascii=False, separators=(",", ":")).encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(data)))
        if close:
            self.send_header("Connection", "close")
        for key, value in (headers or {}).items():
            self.send_header(key, value)
        self.end_headers()
        self.wfile.write(data)

    def _send_empty(self, status):
        close = self._close_if_body_unread()
        self.send_response(status)
        self.send_header("Content-Length", "0")
        if close:
            self.send_header("Connection", "close")
        self.end_headers()

    def _send_error(self, error):
        headers = {}
        if error.status == 401:
            if error.code == "INVALID_CREDENTIALS":
                headers["WWW-Authenticate"] = 'CourseLogin realm="common-v1"'
            else:
                headers["WWW-Authenticate"] = "Bearer"
        self._send_json(error.status, {"code": error.code, "message": error.message}, headers)

    # ---------- routes ----------

    def _route(self, method):
        path = urlsplit(self.path).path
        if method == "GET" and path == "/v1/ready":
            return self._handle_ready()
        if method == "POST" and path == "/v1/bootstrap":
            return self._handle_bootstrap()
        if method == "POST" and path == "/v1/accounts":
            return self._handle_register()
        if method == "GET" and path == "/v1/accounts":
            return self._send_json(200, self.state.accounts.list_accounts(self._header_token()))
        if method == "POST" and path == "/v1/auth/login":
            return self._handle_login()
        if method == "POST" and path == "/v1/auth/logout":
            self.state.accounts.logout(self._header_token())
            return self._send_empty(204)
        if method == "GET" and path == "/v1/me":
            return self._send_json(200, self.state.accounts.current(self._header_token()))
        match = re.fullmatch(r"/v1/accounts/([^/]+)/access", path)
        if method == "PUT" and match:
            return self._handle_access(unquote(match.group(1)))
        if path == "/v1/item":
            return self._handle_item(method)
        raise ApiError(404, "NOT_FOUND", "route not found")

    def _handle_ready(self):
        if self.state.db is None:
            raise ApiError(503, "NOT_READY", "storage is not ready")
        self._send_json(200, {
            "ready": True,
            "contract": "common-v1",
            "project": PROJECT,
            "initialized": self.state.initialized(),
        })

    def _handle_bootstrap(self):
        token = self._header_token()
        expected = self.state.bootstrap_token
        if not expected or token is None or not hmac.compare_digest(
            token.encode("utf-8"), expected.encode("utf-8")
        ):
            raise ApiError(401, "UNAUTHENTICATED", "invalid bootstrap token")
        body = self._read_json()
        username, password, _ = _parse_credentials(body, allow_display_name=False)
        account = self.state.accounts.bootstrap(username, password)
        self._send_json(201, account)

    def _handle_register(self):
        body = self._read_json()
        username, password, display_name = _parse_credentials(body, allow_display_name=True)
        if display_name is None:
            display_name = username
        account = self.state.accounts.register(username, password, display_name)
        self._send_json(201, account)

    def _handle_login(self):
        body = self._read_json()
        username, password, _ = _parse_credentials(body, allow_display_name=False)
        result = self.state.accounts.login(username, password)
        self._send_json(200, result)

    def _handle_access(self, target_id):
        actor = self._authenticate()
        self.state.accounts.require_admin(actor)
        target = self.state.db.get_account(target_id)
        if target is None:
            raise ApiError(404, "NOT_FOUND", "account not found")
        if target_id == actor["id"] or target_id == self.state.db.initial_admin_id():
            raise ApiError(403, "FORBIDDEN", "this account cannot be modified")
        body = self._read_json()
        role, status = _parse_access(body)
        account = self.state.accounts.update_access(actor, target_id, role, status)
        self._send_json(200, account)

    def _handle_item(self, method):
        actor = self._authenticate()
        if method != "GET":
            self.state.accounts.require_admin(actor)
        if method == "POST":
            self._query_params(set())
            body = self._read_json()
            value = _parse_value(body)
            self._send_json(201, self.state.items.create_ticket_type(value))
            return
        if method == "GET":
            params = self._query_params({"id"})
            if "id" in params:
                item_id = self._item_id(params["id"], required=True)
                self._send_json(200, self.state.items.get_ticket_type(item_id))
            else:
                self._send_json(200, self.state.items.list_ticket_types())
            return
        if method == "PATCH":
            params = self._query_params({"id"}, required=("id",))
            item_id = self._item_id(params["id"], required=True)
            body = self._read_json()
            value = _parse_value(body)
            self._send_json(200, self.state.items.update_ticket_price(item_id, value))
            return
        if method == "DELETE":
            params = self._query_params({"id"}, required=("id",))
            item_id = self._item_id(params["id"], required=True)
            self.state.items.delete_ticket_type(item_id)
            self._send_empty(204)
            return
        raise ApiError(404, "NOT_FOUND", "route not found")


def main():
    data_dir = os.environ.get("DATA_DIR", "/data")
    bootstrap_token = os.environ.get("COURSE_BOOTSTRAP_TOKEN", "")
    host = os.environ.get("HOST", "0.0.0.0")
    port = int(os.environ.get("PORT", "8080"))
    state = ServerState(data_dir, bootstrap_token)
    server = ThreadingHTTPServer((host, port), Handler)
    server.daemon_threads = True
    server.state = state
    print("lab5 events API listening on %s:%d" % (host, port), flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()


if __name__ == "__main__":
    main()
