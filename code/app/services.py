"""Application services: account management and event ticket records."""

import hashlib
import hmac
import secrets

PROJECT = "events"
DEFAULT_ROLE = "participant"
ADMIN_ROLE = "admin"
SUPPORTED_ROLES = frozenset({"participant", "organizer", "checker", "admin"})
ADMIN_DISPLAY_NAME = "课程业务管理员"

DEFAULT_ACTIVITY = "城市之光交响音乐会"
DEFAULT_SESSION = "2026-12-01 19:30"
DEFAULT_TICKET_NAME = "默认票种"
DEFAULT_QUOTA = 50


class ApiError(Exception):
    def __init__(self, status, code, message):
        super().__init__(message)
        self.status = status
        self.code = code
        self.message = message


def _hash_password(password):
    salt = secrets.token_bytes(16)
    digest = hashlib.pbkdf2_hmac(
        "sha256", password.encode("utf-8"), salt, 150_000
    )
    return salt, digest


def _verify_password(password, salt, expected):
    digest = hashlib.pbkdf2_hmac(
        "sha256", password.encode("utf-8"), salt, 150_000
    )
    return hmac.compare_digest(digest, expected)


def _public_account(row):
    return {
        "id": row["id"],
        "username": row["username"],
        "displayName": row["display_name"],
        "role": row["role"],
        "status": row["status"],
    }


class AccountService:
    def __init__(self, db):
        self.db = db

    def bootstrap(self, username, password):
        salt, digest = _hash_password(password)
        row = self.db.bootstrap_account(
            username,
            ADMIN_DISPLAY_NAME,
            ADMIN_ROLE,
            "active",
            salt,
            digest,
        )
        if row is None:
            raise ApiError(409, "ALREADY_INITIALIZED", "service is already initialized")
        return _public_account(row)

    def register(self, username, password, display_name):
        salt, digest = _hash_password(password)
        state, row = self.db.create_account(
            username,
            display_name,
            DEFAULT_ROLE,
            "active",
            salt,
            digest,
        )
        if state == "not_initialized":
            raise ApiError(409, "NOT_INITIALIZED", "service is not initialized")
        if state == "username_taken":
            raise ApiError(409, "USERNAME_TAKEN", "username is already registered")
        return _public_account(row)

    def login(self, username, password):
        row = self.db.get_account_by_username(username)
        if row is None or row["status"] != "active":
            raise ApiError(401, "INVALID_CREDENTIALS", "invalid username or password")
        if not _verify_password(password, row["password_salt"], row["password_hash"]):
            raise ApiError(401, "INVALID_CREDENTIALS", "invalid username or password")
        token = self.db.issue_token(row["id"])
        if token is None:
            raise ApiError(401, "INVALID_CREDENTIALS", "invalid username or password")
        return {"accessToken": token, "tokenType": "Bearer",
                "user": _public_account(row)}

    def authenticate(self, token):
        if not token:
            raise ApiError(401, "UNAUTHENTICATED", "missing bearer token")
        row = self.db.get_account_by_token(token)
        if row is None or row["status"] != "active":
            raise ApiError(401, "UNAUTHENTICATED", "invalid or expired bearer token")
        return row

    def logout(self, token):
        self.authenticate(token)
        self.db.revoke_token(token)

    def current(self, token):
        return _public_account(self.authenticate(token))

    def require_admin(self, actor):
        if actor["role"] != ADMIN_ROLE:
            raise ApiError(403, "FORBIDDEN", "administrator role is required")

    def list_accounts(self, token):
        actor = self.authenticate(token)
        self.require_admin(actor)
        return {"items": self.db.list_accounts()}

    def update_access(self, actor, target_id, role, status):
        self.require_admin(actor)
        result, row = self.db.update_account_access(
            actor["id"], target_id, role, status
        )
        if result == "not_found":
            raise ApiError(404, "NOT_FOUND", "account not found")
        if result == "forbidden":
            raise ApiError(403, "FORBIDDEN", "this account cannot be modified")
        return row


class TicketTypeService:
    """The event project's ticket-type record logic behind /v1/item."""

    def __init__(self, db):
        self.db = db

    def create_ticket_type(self, price_cents):
        # value 对应票种价格（分）；其余活动、场次、票种名和名额由服务端补齐。
        item_id = self.db.create_item(
            price_cents,
            DEFAULT_ACTIVITY,
            DEFAULT_SESSION,
            DEFAULT_TICKET_NAME,
            DEFAULT_QUOTA,
        )
        return {"id": item_id}

    @staticmethod
    def _public_item(row):
        return {"id": row["id"], "value": row["value"]}

    def list_ticket_types(self):
        return {"items": [self._public_item(r) for r in self.db.list_items()]}

    def get_ticket_type(self, item_id):
        row = self.db.get_item(item_id)
        if row is None:
            raise ApiError(404, "NOT_FOUND", "item not found")
        return self._public_item(row)

    def update_ticket_price(self, item_id, price_cents):
        row = self.db.get_item(item_id)
        if row is None:
            raise ApiError(404, "NOT_FOUND", "item not found")
        updated = self.db.update_item(item_id, price_cents)
        return self._public_item(updated)

    def delete_ticket_type(self, item_id):
        if not self.db.delete_item(item_id):
            raise ApiError(404, "NOT_FOUND", "item not found")
