"""SQLite persistence for the lab5 HTTP service."""

import os
import secrets
import sqlite3
import threading


class Database:
    def __init__(self, data_dir):
        self.data_dir = data_dir
        os.makedirs(data_dir, exist_ok=True)
        self.path = os.path.join(data_dir, "lab5.sqlite3")
        self.lock = threading.RLock()
        self.conn = sqlite3.connect(self.path, check_same_thread=False, timeout=30)
        self.conn.row_factory = sqlite3.Row
        with self.lock:
            self.conn.execute("PRAGMA journal_mode=WAL")
            self.conn.execute("PRAGMA synchronous=NORMAL")
            self.conn.execute("PRAGMA foreign_keys=ON")
            self._create_schema()
            self.conn.commit()

    def _create_schema(self):
        self.conn.executescript(
            """
            CREATE TABLE IF NOT EXISTS meta (
                key TEXT PRIMARY KEY,
                value TEXT NOT NULL
            );
            CREATE TABLE IF NOT EXISTS accounts (
                id TEXT PRIMARY KEY,
                username TEXT NOT NULL UNIQUE,
                display_name TEXT NOT NULL,
                role TEXT NOT NULL,
                status TEXT NOT NULL,
                password_salt BLOB NOT NULL,
                password_hash BLOB NOT NULL
            );
            CREATE TABLE IF NOT EXISTS tokens (
                token TEXT PRIMARY KEY,
                account_id TEXT NOT NULL,
                created_at INTEGER NOT NULL,
                FOREIGN KEY(account_id) REFERENCES accounts(id) ON DELETE CASCADE
            );
            CREATE TABLE IF NOT EXISTS items (
                id TEXT PRIMARY KEY,
                value INTEGER NOT NULL CHECK(value >= 0 AND value <= 1000000),
                activity_name TEXT NOT NULL,
                session_name TEXT NOT NULL,
                ticket_name TEXT NOT NULL,
                quota INTEGER NOT NULL
            );
            """
        )

    # ---------- meta/counters ----------

    def _meta_get(self, key):
        row = self.conn.execute("SELECT value FROM meta WHERE key = ?", (key,)).fetchone()
        return row["value"] if row is not None else None

    def _meta_set(self, key, value):
        self.conn.execute(
            "INSERT INTO meta(key, value) VALUES(?, ?) "
            "ON CONFLICT(key) DO UPDATE SET value = excluded.value",
            (key, value),
        )

    def _initialized_locked(self):
        if self._meta_get("initialized") == "1":
            return True
        row = self.conn.execute("SELECT 1 FROM accounts LIMIT 1").fetchone()
        return row is not None

    def is_initialized(self):
        with self.lock:
            return self._initialized_locked()

    def _alloc_id_locked(self, counter_key, prefix):
        row = self.conn.execute("SELECT value FROM meta WHERE key = ?", (counter_key,)).fetchone()
        number = int(row["value"]) if row is not None else 1
        self._meta_set(counter_key, str(number + 1))
        return "%s%08d" % (prefix, number)

    def initial_admin_id(self):
        with self.lock:
            return self._meta_get("initial_admin_id")

    # ---------- accounts ----------

    @staticmethod
    def _row_to_account(row):
        return {
            "id": row["id"],
            "username": row["username"],
            "displayName": row["display_name"],
            "role": row["role"],
            "status": row["status"],
        }

    def _get_account_locked(self, account_id):
        return self.conn.execute(
            "SELECT * FROM accounts WHERE id = ?", (account_id,)
        ).fetchone()

    def get_account(self, account_id):
        with self.lock:
            return self._get_account_locked(account_id)

    def get_account_by_username(self, username):
        with self.lock:
            return self.conn.execute(
                "SELECT * FROM accounts WHERE username = ?", (username,)
            ).fetchone()

    def get_account_by_token(self, token):
        with self.lock:
            return self.conn.execute(
                "SELECT a.* FROM tokens t JOIN accounts a ON a.id = t.account_id "
                "WHERE t.token = ?",
                (token,),
            ).fetchone()

    def list_accounts(self):
        with self.lock:
            rows = self.conn.execute(
                "SELECT * FROM accounts ORDER BY id ASC"
            ).fetchall()
            return [self._row_to_account(r) for r in rows]

    def bootstrap_account(self, username, display_name, role, status,
                          salt, password_hash):
        with self.lock:
            if self._initialized_locked():
                return None
            with self.conn:
                account_id = self._alloc_id_locked("next_account", "u")
                self.conn.execute(
                    "INSERT INTO accounts(id, username, display_name, role, status, "
                    "password_salt, password_hash) VALUES(?,?,?,?,?,?,?)",
                    (account_id, username, display_name, role, status,
                     sqlite3.Binary(salt), sqlite3.Binary(password_hash)),
                )
                self._meta_set("initialized", "1")
                self._meta_set("initial_admin_id", account_id)
                row = self._get_account_locked(account_id)
            return row

    def create_account(self, username, display_name, role, status,
                       salt, password_hash):
        with self.lock:
            if not self._initialized_locked():
                return "not_initialized", None
            row = self.conn.execute(
                "SELECT 1 FROM accounts WHERE username = ?", (username,)
            ).fetchone()
            if row is not None:
                return "username_taken", None
            with self.conn:
                account_id = self._alloc_id_locked("next_account", "u")
                self.conn.execute(
                    "INSERT INTO accounts(id, username, display_name, role, status, "
                    "password_salt, password_hash) VALUES(?,?,?,?,?,?,?)",
                    (account_id, username, display_name, role, status,
                     sqlite3.Binary(salt), sqlite3.Binary(password_hash)),
                )
                row = self._get_account_locked(account_id)
            return "ok", row

    def update_account_access(self, actor_id, target_id, role, status):
        with self.lock:
            target = self._get_account_locked(target_id)
            if target is None:
                return "not_found", None
            initial_admin = self._meta_get("initial_admin_id")
            if target_id == actor_id or target_id == initial_admin:
                return "forbidden", self._row_to_account(target)
            changed = target["role"] != role or target["status"] != status
            with self.conn:
                self.conn.execute(
                    "UPDATE accounts SET role = ?, status = ? WHERE id = ?",
                    (role, status, target_id),
                )
                if changed:
                    self.conn.execute(
                        "DELETE FROM tokens WHERE account_id = ?", (target_id,)
                    )
                updated = self._get_account_locked(target_id)
            return "ok", self._row_to_account(updated)

    # ---------- tokens ----------

    def issue_token(self, account_id):
        with self.lock:
            row = self._get_account_locked(account_id)
            if row is None or row["status"] != "active":
                return None
            for _ in range(5):
                token = secrets.token_urlsafe(32)
                try:
                    with self.conn:
                        self.conn.execute(
                            "INSERT INTO tokens(token, account_id, created_at) "
                            "VALUES(?,?,strftime('%s','now'))",
                            (token, account_id),
                        )
                    return token
                except sqlite3.IntegrityError:
                    continue
            raise RuntimeError("could not allocate a unique access token")

    def revoke_token(self, token):
        with self.lock:
            with self.conn:
                self.conn.execute("DELETE FROM tokens WHERE token = ?", (token,))

    # ---------- ticket item records ----------

    def create_item(self, value, activity_name, session_name, ticket_name, quota):
        with self.lock:
            with self.conn:
                item_id = self._alloc_id_locked("next_item", "I")
                self.conn.execute(
                    "INSERT INTO items(id, value, activity_name, session_name, "
                    "ticket_name, quota) VALUES(?,?,?,?,?,?)",
                    (item_id, value, activity_name, session_name, ticket_name, quota),
                )
            return item_id

    def get_item(self, item_id):
        with self.lock:
            return self.conn.execute(
                "SELECT * FROM items WHERE id = ?", (item_id,)
            ).fetchone()

    def list_items(self):
        with self.lock:
            return self.conn.execute(
                "SELECT * FROM items ORDER BY id ASC"
            ).fetchall()

    def update_item(self, item_id, value):
        with self.lock:
            with self.conn:
                self.conn.execute(
                    "UPDATE items SET value = ? WHERE id = ?", (value, item_id)
                )
            return self._get_item_locked(item_id)

    def _get_item_locked(self, item_id):
        return self.conn.execute(
            "SELECT * FROM items WHERE id = ?", (item_id,)
        ).fetchone()

    def delete_item(self, item_id):
        with self.lock:
            with self.conn:
                cur = self.conn.execute("DELETE FROM items WHERE id = ?", (item_id,))
            return cur.rowcount > 0
