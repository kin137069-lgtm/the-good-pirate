#!/usr/bin/env python3
"""Repack an IPA with an expanded Info.plist and verify the result.

Manual/ad-hoc packaging must never ship Xcode build-setting placeholders
such as $(PRODUCT_BUNDLE_IDENTIFIER) or $(EXECUTABLE_NAME): LiveContainer
uses those literal strings as paths and fails to map the executable.
This tool expands the two known placeholders, refuses any other $(...)
placeholder in Info.plist or entry names, and proves every non-plist
entry (including the executable) is byte-identical to the input.

Usage:
  repack_ipa_expanded_plist.py INPUT.ipa OUTPUT.ipa
  repack_ipa_expanded_plist.py --verify-only INPUT.ipa
"""

import hashlib
import os
import plistlib
import shutil
import sys
import tempfile
import zipfile

BUNDLE_ID = "local.hamza.thegoodpirate.full"
EXECUTABLE = "TheGoodPirateFull"
REPLACEMENTS = {
    "$(PRODUCT_BUNDLE_IDENTIFIER)": BUNDLE_ID,
    "$(EXECUTABLE_NAME)": EXECUTABLE,
}


def strings(value):
    if isinstance(value, str):
        yield value
    elif isinstance(value, dict):
        for item in value.values():
            yield from strings(item)
    elif isinstance(value, (list, tuple)):
        for item in value:
            yield from strings(item)


def expand(value):
    if isinstance(value, str):
        for placeholder, literal in REPLACEMENTS.items():
            value = value.replace(placeholder, literal)
        return value
    if isinstance(value, dict):
        return {key: expand(item) for key, item in value.items()}
    if isinstance(value, list):
        return [expand(item) for item in value]
    if isinstance(value, tuple):
        return tuple(expand(item) for item in value)
    return value


def find_plist(zf):
    candidates = [
        info for info in zf.infolist()
        if info.filename.count("/") == 2
        and info.filename.startswith("Payload/")
        and info.filename.endswith(".app/Info.plist")
    ]
    if len(candidates) != 1:
        raise SystemExit(
            "expected exactly one Payload/*.app/Info.plist, found %d"
            % len(candidates)
        )
    return candidates[0]


def verify(path, expected_hashes=None):
    with zipfile.ZipFile(path) as zf:
        bad_names = [info.filename for info in zf.infolist()
                     if "$(" in info.filename]
        if bad_names:
            raise SystemExit("placeholder in IPA entry names: %r" % bad_names)
        plist_info = find_plist(zf)
        plist_bytes = zf.read(plist_info.filename)
        if b"$(" in plist_bytes:
            raise SystemExit("unexpanded $(...) placeholder in Info.plist")
        plist = plistlib.loads(plist_bytes)
        placeholders = sorted({s for s in strings(plist) if "$(" in s})
        if placeholders:
            raise SystemExit("unexpanded plist placeholders: %r" % placeholders)
        if plist.get("CFBundleIdentifier") != BUNDLE_ID:
            raise SystemExit("unexpected CFBundleIdentifier: %r"
                             % plist.get("CFBundleIdentifier"))
        if plist.get("CFBundleExecutable") != EXECUTABLE:
            raise SystemExit("unexpected CFBundleExecutable: %r"
                             % plist.get("CFBundleExecutable"))
        app_prefix = plist_info.filename[:-len("Info.plist")]
        exe_name = app_prefix + EXECUTABLE
        try:
            exe_info = zf.getinfo(exe_name)
        except KeyError:
            raise SystemExit("executable entry missing: %s" % exe_name)
        if not (exe_info.external_attr >> 16) & 0o111:
            raise SystemExit("executable entry is not +x: %s" % exe_name)
        hashes = {}
        msl_count = 0
        for info in zf.infolist():
            if info.is_dir():
                continue
            digest = hashlib.sha256()
            with zf.open(info) as stream:
                shutil.copyfileobj(stream, _HashSink(digest), 1024 * 1024)
            hashes[info.filename] = digest.hexdigest()
            if info.filename.startswith(app_prefix + "msl/") \
                    and info.filename.endswith(".msl"):
                msl_count += 1
        if expected_hashes is not None:
            if set(hashes) != set(expected_hashes):
                raise SystemExit("entry set changed during repack")
            changed = [name for name in hashes
                       if name != plist_info.filename
                       and hashes[name] != expected_hashes[name]]
            if changed:
                raise SystemExit("non-plist entries changed: %r" % changed[:10])
    return {
        "entries": len(hashes),
        "msl": msl_count,
        "exe_sha256": hashes[exe_name],
        "version": plist.get("CFBundleShortVersionString"),
        "build": plist.get("CFBundleVersion"),
        "plist": plist_info.filename,
    }


class _HashSink:
    def __init__(self, digest):
        self.digest = digest

    def write(self, data):
        self.digest.update(data)
        return len(data)


def entry_hashes(path):
    hashes = {}
    with zipfile.ZipFile(path) as zf:
        for info in zf.infolist():
            if info.is_dir():
                continue
            digest = hashlib.sha256()
            with zf.open(info) as stream:
                shutil.copyfileobj(stream, _HashSink(digest), 1024 * 1024)
            hashes[info.filename] = digest.hexdigest()
    return hashes


def repack(source, destination):
    if os.path.abspath(source) == os.path.abspath(destination):
        raise SystemExit("output must differ from input")
    before = entry_hashes(source)
    with zipfile.ZipFile(source) as zin:
        plist_info = find_plist(zin)
        plist = plistlib.loads(zin.read(plist_info.filename))
        expanded = expand(plist)
        placeholders = sorted({s for s in strings(expanded) if "$(" in s})
        if placeholders:
            raise SystemExit("unknown plist placeholders, refusing: %r"
                             % placeholders)
        # Preserve the source plist's XML style/order as closely as
        # plistlib allows; only placeholder values change semantically.
        new_plist = plistlib.dumps(expanded, fmt=plistlib.FMT_XML,
                                   sort_keys=False)
        fd, tmp = tempfile.mkstemp(prefix=".repack-", suffix=".ipa",
                                   dir=os.path.dirname(
                                       os.path.abspath(destination)))
        os.close(fd)
        try:
            with zipfile.ZipFile(tmp, "w", zipfile.ZIP_DEFLATED,
                                 compresslevel=6) as zout:
                for info in zin.infolist():
                    # ZipInfo carries name, timestamp, permissions and
                    # other metadata; copy it rather than inventing new
                    # entry metadata during a plist-only repack.
                    new_info = zipfile.ZipInfo(info.filename, info.date_time)
                    new_info.compress_type = info.compress_type
                    new_info.comment = info.comment
                    new_info.extra = info.extra
                    new_info.internal_attr = info.internal_attr
                    new_info.external_attr = info.external_attr
                    new_info.create_system = info.create_system
                    if info.filename == plist_info.filename:
                        zout.writestr(new_info, new_plist)
                    elif info.is_dir():
                        zout.writestr(new_info, b"")
                    else:
                        with zin.open(info) as stream:
                            with zout.open(new_info, "w",
                                           force_zip64=True) as out:
                                shutil.copyfileobj(stream, out,
                                                   1024 * 1024)
            result = verify(tmp, expected_hashes=before)
            os.replace(tmp, destination)
        except BaseException:
            if os.path.exists(tmp):
                os.unlink(tmp)
            raise
    return result


def main(argv):
    if len(argv) == 3 and argv[1] == "--verify-only":
        result = verify(argv[2])
    elif len(argv) == 3:
        result = repack(argv[1], argv[2])
    else:
        print(__doc__.strip(), file=sys.stderr)
        return 2
    print("IPA plist guard OK: entries=%(entries)d msl=%(msl)d "
          "version=%(version)s build=%(build)s exe_sha256=%(exe_sha256)s"
          % result)
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))
