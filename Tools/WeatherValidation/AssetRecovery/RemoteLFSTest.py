"""Offline protocol fixtures. Run with python RemoteLFSTest.py."""
import hashlib
from io import BytesIO
import socket
import unittest
from urllib.error import HTTPError, URLError
from unittest.mock import patch

import RemoteLFS as lfs


class Response(BytesIO):
    status = 200


class RemoteTests(unittest.TestCase):
    def setUp(self):
        self.binary = bytes.fromhex("c1832a9e00ff")
        self.oid = hashlib.sha256(self.binary).hexdigest()
        self.obj = {"oid": self.oid, "size": len(self.binary),
                    "actions": {"download": {"href": "https://example.invalid/object"}}}

    def fetch(self, data):
        with patch.object(lfs.OPENER, "open", return_value=Response(data)):
            return lfs.download(self.obj, self.oid, len(self.binary))

    def test_hash_and_size_required(self):
        self.assertEqual(self.fetch(self.binary)["status"], "verified")
        self.assertEqual(self.fetch(self.binary[::-1])["status"], "payload_mismatch")
        self.assertEqual(self.fetch(self.binary[:-1])["status"], "payload_mismatch")
        self.assertEqual(self.fetch(self.binary * 2)["status"], "oversize_payload")

    def test_pointer_rejected(self):
        self.binary = b"version https://git-lfs.github.com/spec/v1\n"
        self.oid = hashlib.sha256(self.binary).hexdigest()
        self.obj.update(oid=self.oid, size=len(self.binary))
        self.assertEqual(self.fetch(self.binary)["status"], "pointer_received")

    def test_batch_failure_scoped_and_sanitized(self):
        error = HTTPError(lfs.ENDPOINT, 404, "", {}, BytesIO(b'{"message":"Not found https://repo.test/secret?signature=x"}'))
        with patch.object(lfs.OPENER, "open", side_effect=error):
            _, result = lfs.batch([(self.oid, 6)], "fixture")
        self.assertEqual(result, {"status": "batch_http_error", "http_status": 404, "message": "Not found [URL]"})
        self.assertEqual(lfs.failure(URLError(socket.gaierror()), "batch")["status"], "batch_dns_error")

    def test_object_404_confirmed_and_deduplicated(self):
        self.obj["error"] = {"code": 404, "message": "Object does not exist"}
        rows = [{"oid": self.oid, "size": 6, "path": name, "in_historical_missing": True} for name in ("a", "b")]
        with patch.object(lfs, "batch", return_value=({self.oid: self.obj}, None)) as call:
            result = lfs.verify(rows, None)
        self.assertEqual(call.call_count, 2)
        self.assertEqual(call.call_args.args[0], [(self.oid, 6)])
        self.assertEqual(result[0]["confirmation"]["code"], 404)
        self.assertEqual(result[1]["path"], "b")

    def test_mismatch_does_not_download(self):
        self.assertEqual(lfs.download(self.obj, self.oid, 100)["status"], "missing_or_mismatched_batch_response")
        self.assertEqual(lfs.download(None, self.oid, 6)["status"], "missing_or_mismatched_batch_response")


if __name__ == "__main__":
    unittest.main()
