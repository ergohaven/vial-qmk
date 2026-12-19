"""Atomic, source-bound checkpoints for the local firmware release builder."""

from functools import lru_cache
import hashlib
import json
import os
from pathlib import Path
import shutil
import tempfile


def digest(data):
    return hashlib.sha256(data).hexdigest()


def fingerprint(value):
    return digest(json.dumps(value, sort_keys=True, separators=(',', ':')).encode())


@lru_cache(maxsize=128)
def _tool_digest(path, stamp):
    checksum = hashlib.sha256()
    with path.open('rb') as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b''):
            checksum.update(chunk)
    return checksum.hexdigest()


def tools_identity(names, cwd):
    search = os.pathsep.join(str(cwd / part) for part in os.get_exec_path())
    tools = {}
    for name in names:
        command = shutil.which(str(cwd / name) if os.path.dirname(name) else name, path=search)
        if command:
            path = Path(command).resolve(strict=True)
            stat = path.stat()
            stamp = (stat.st_dev, stat.st_ino, stat.st_size, stat.st_mtime_ns, stat.st_ctime_ns)
            tools[name] = [command, str(path), _tool_digest(path, stamp)]
        else:
            tools[name] = None
    return tools


def checkpoint_root(path, source, output):
    path = path.resolve()
    if path.is_relative_to(source) or path.is_relative_to(output) or output.is_relative_to(path):
        raise ValueError('Checkpoint directory must be separate from source and release output')
    return path


class Checkpoints:
    def __init__(self, root, inputs):
        self.key = fingerprint({'format': 1, 'inputs': inputs})
        self.directory = root / self.key

    def load(self, name):
        path = self.directory / (name + '.checkpoint')
        if path.is_symlink() or self.directory.is_symlink():
            raise ValueError(f'Unsafe checkpoint path: {path}')
        try:
            with path.open('rb') as stream:
                header = json.loads(stream.readline(4096))
                body = stream.read()
        except FileNotFoundError:
            return None
        except ValueError:
            return None
        if not isinstance(header, dict) or header.get('key') != self.key or header.get('name') != name:
            return None
        split = header.get('image_bytes')
        if type(split) is not int or not 0 < split <= len(body) or header.get('sha256') != digest(body):
            return None
        return body[:split], body[split:]

    def save(self, name, image, raw=b''):
        if self.directory.is_symlink():
            raise ValueError(f'Unsafe checkpoint directory: {self.directory}')
        self.directory.mkdir(parents=True, exist_ok=True)
        path = self.directory / (name + '.checkpoint')
        header = {'key': self.key, 'name': name, 'image_bytes': len(image), 'sha256': digest(image + raw)}
        # Publish the receipt and both payloads together, never a partial role.
        with tempfile.TemporaryDirectory(prefix='.writing-', dir=self.directory) as tmp:
            pending = Path(tmp) / path.name
            with pending.open('wb') as stream:
                stream.write(json.dumps(header).encode() + b'\n')
                stream.write(image)
                stream.write(raw)
            pending.replace(path)
