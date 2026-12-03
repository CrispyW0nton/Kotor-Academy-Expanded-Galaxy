"""Resume public GitHub release parts against an independently trusted index.

This module never contacts community sites. The caller requests an explicit fetch.
"""
import os
import re
from urllib.parse import urlsplit
from urllib.request import HTTPRedirectHandler, Request, build_opener

from installer.common_v1 import Refused, contained, digest, hash_value, no_links, relative
from installer.lease_v1 import lease
from installer.release_v1 import ASSET_LIMIT

HOSTS = frozenset(("github.com", "release-assets.githubusercontent.com", "objects.githubusercontent.com"))
CHUNK = 1024 * 1024


def release_url(url, *, origin=False):
    address = urlsplit(url)
    if (address.scheme != "https" or address.hostname not in HOSTS or address.username or address.password or
            address.port not in (None, 443) or address.fragment):
        raise Refused("Release URL must use public GitHub HTTPS")
    if origin and (address.hostname != "github.com" or address.query or
                   not re.fullmatch(r"/[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+/releases/download/[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+",
                                    address.path)):
        raise Refused("Use the exact public GitHub release asset URL")
    return address


class ReleaseRedirects(HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        release_url(newurl)
        return super().redirect_request(req, fp, code, msg, headers, newurl)


def verified_file(path, count, sha):
    return path.is_file() and path.stat().st_size == count and digest(path) == sha


def publish_part(partial, final):
    # The lease serializes this installer. Windows rename also refuses an
    # independently created destination. POSIX link makes fixtures exclusive.
    if os.name == "nt":
        partial.rename(final)
    else:
        os.link(partial, final)
        partial.unlink()


def download_part(asset, url, directory, *, opener=None):
    name, count, sha = asset["name"], asset["bytes"], hash_value(asset["sha256"])
    if len(relative(name)) != 1 or type(count) is not int or not 0 < count <= ASSET_LIMIT:
        raise Refused("Invalid release part name or size")
    location = release_url(url, origin=True)
    if location.path.rsplit("/", 1)[-1] != name:
        raise Refused("Release asset URL/name mismatch")
    directory = no_links(directory).resolve()
    if not directory.is_dir():
        raise Refused("Choose a local download folder first")
    final = contained(directory, name, writable=True)
    partial = contained(directory, name + "." + sha + ".partial", writable=True)
    with lease(final):
        if final.exists():
            if not verified_file(final, count, sha):
                raise Refused("Existing release part has the wrong size or hash: " + name)
            return {"status": "PRESENT", "file": str(final), "bytes": count}
        offset = partial.stat().st_size if partial.exists() else 0
        if offset > count:
            raise Refused("Partial file exceeds its expected size. Retain it and choose a fresh folder.")
        if offset < count:
            request_headers = {"Accept-Encoding": "identity", "User-Agent": "KotorAcademyBetaSetup/1"}
            if offset:
                request_headers["Range"] = f"bytes={offset}-"
            requester = opener or build_opener(ReleaseRedirects())
            with requester.open(Request(url, headers=request_headers), timeout=30) as response:
                release_url(response.geturl())
                expected_status = 206 if offset else 200
                expected_range = f"bytes {offset}-{count - 1}/{count}"
                if (response.status != expected_status or response.headers.get("Content-Encoding") not in (None, "identity") or
                        response.headers.get("Content-Length") != str(count - offset) or
                        (offset and response.headers.get("Content-Range") != expected_range)):
                    raise Refused("Server response does not match expected release bytes; partial preserved")
                mode = "ab" if partial.exists() else "xb"
                with partial.open(mode) as stream:
                    if stream.tell() != offset:
                        raise Refused("Partial changed while opening")
                    remaining = count - offset
                    while remaining:
                        block = response.read(min(remaining, CHUNK))
                        if not block:
                            raise Refused("Transfer interrupted. The existing prefix can be resumed.")
                        stream.write(block)
                        remaining -= len(block)
                    if response.read(1):
                        raise Refused("Release response exceeded the declared size")
                    stream.flush()
                    os.fsync(stream.fileno())
        if not verified_file(partial, count, sha):
            raise Refused("Part SHA-256 mismatch. Retain the partial and choose a fresh folder.")
        publish_part(partial, final)
    return {"status": "VERIFIED", "file": str(final), "bytes": count}
