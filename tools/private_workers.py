#!/usr/bin/env python3
"""Leased Linux Wine workers with private Win32 prefixes and X servers."""
import argparse
import contextlib
import ctypes
import hashlib
import errno
import fcntl
import json
import os
import pwd
import random
from pathlib import Path
import re
import shutil
import signal
import subprocess
import sys
import tempfile
import threading
import time
import uuid

GIB = 1024 ** 3
DISPLAY_FIRST = 200
DISPLAY_SPREAD = 4096
DISPLAY_WAIT = 15
DRAIN_WAIT = 30
X_STOP_WAIT = 10
COPY_EXCLUDE = {'bin', 'build', 'game', 'cd', 'orig', '.git', 'wineprefix', '.agents', '.codex', '.aws'}
TAG = 'OFS_PRIVATE_OWNER'
REG_KEY = r'HKCU\Software\Wine\WineDbg'
REG_VALUE = 'ShowCrashDialog'
CONFIGURE = ('cmake', '-S', '.', '-B', 'build/win32-retail',
             '-DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/win32-retail.cmake')


class Quarantine(RuntimeError):
    pass


class Cancelled(RuntimeError):
    pass


@contextlib.contextmanager
def cancellation():
    stop = threading.Event()
    received = []

    def cancel(signum, _):
        received.append(signum)
        stop.set()

    old = {sig: signal.signal(sig, cancel) for sig in (signal.SIGINT, signal.SIGTERM)}
    try:
        yield stop, received
    finally:
        for sig, handler in old.items():
            signal.signal(sig, handler)


def capacity(requested, scratch, available_ram=None, available_disk=None):
    if available_ram is None:
        mem = re.search(r'^MemAvailable:\s+(\d+) kB$', Path('/proc/meminfo').read_text(), re.M)
        available_ram = int(mem[1]) * 1024
    if available_disk is None:
        available_disk = shutil.disk_usage(scratch).free
    ram = max(0, (available_ram - 8 * GIB) // (4 * GIB))
    disk = max(0, (available_disk - 13 * GIB) // 4_000_000_000)
    return min(requested, ram, disk), ram, disk


def account_home():
    return Path(pwd.getpwuid(os.getuid()).pw_dir)


def shared_prefix():
    return account_home() / '.wine'


def private_path(path):
    path = Path(path).absolute()
    if '..' in path.parts or any(part.is_symlink() for part in (path, *path.parents)):
        raise ValueError(f'{path}: private paths may not use symlinks or parent traversal')
    if any(path.resolve().is_relative_to(prefix.resolve())
           for prefix in (shared_prefix(), Path.home() / '.wine')):
        raise ValueError(f'{path}: private paths may not enter ~/.wine')
    return path


def registry():
    return private_path(account_home() / 'openfs98-verify/private-leases')


@contextlib.contextmanager
def registry_lock(name, operation):
    root = registry()
    root.mkdir(parents=True, exist_ok=True)
    with private_path(root / name).open('a+') as lock:
        fcntl.flock(lock, operation)
        yield lock


@contextlib.contextmanager
def locked_phase():
    try:
        with registry_lock('gate', fcntl.LOCK_EX | fcntl.LOCK_NB):
            if workers := registered_workers():
                raise Quarantine(f'{workers[0]}: private lease needs recovery')
            yield
    except BlockingIOError as exc:
        raise Quarantine('private leases are held; locked phase cannot start') from exc


def registered_workers():
    return [Path(entry.read_text().strip() or entry) for entry in sorted(registry().glob('*.worker'))]


def worker_entry(path):
    return registry() / (hashlib.sha256(os.fsencode(path)).hexdigest() + '.worker')


class Budget:
    """Reserve capacity across coordinators. Child matrices borrow an inherited lease FD."""

    def __init__(self, scratch, fd=None):
        self.device = scratch.stat().st_dev
        self.path = None
        self.fd = fd
        if fd is not None:
            identity = os.fstat(fd)
            self.path = next((path for path in registry().glob('*.budget')
                              if os.path.samestat(path.stat(), identity)), None)
            if self.path is None:
                raise ValueError('matrix budget FD does not identify a registered lease')
            self.stream = None
        else:
            self.path = registry() / f'{uuid.uuid4().hex}.budget'
            with registry_lock('capacity', fcntl.LOCK_EX):
                self.stream = self.path.open('x+')
                self.fd = self.stream.fileno()
                fcntl.flock(self.fd, fcntl.LOCK_EX)

    def close(self):
        if self.stream is not None:
            # The child may still hold this lock if its coordinator was killed.
            self.stream.close()

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.close()

    def fit(self, requested, scratch, *, reserve=False):
        with registry_lock('capacity', fcntl.LOCK_EX):
            _, ram, disk = capacity(requested, scratch)
            for path in registry().glob('*.budget'):
                if path == self.path:
                    continue
                with path.open('r') as other:
                    try:
                        fcntl.flock(other, fcntl.LOCK_EX | fcntl.LOCK_NB)
                    except BlockingIOError:
                        if data := other.read():
                            device, slots = json.loads(data)
                            ram -= slots
                            if device == self.device:
                                disk -= slots
                    else:
                        path.unlink()
            if self.stream is None:
                with self.path.open() as lease:
                    device, slots = json.load(lease)
                if device != self.device or not 0 < requested <= slots:
                    raise ValueError('matrix requested slots outside its parent reservation')
            result = min(requested, max(0, ram), max(0, disk))
            if reserve:
                self.stream.seek(0)
                self.stream.write(json.dumps([self.device, result]))
                self.stream.truncate()
                self.stream.flush()
            return result, max(0, ram), max(0, disk)


@contextlib.contextmanager
def preserve_quarantine(error):
    try:
        yield
    except OSError as exc:
        if not isinstance(error, Quarantine):
            raise
        report_quarantine(f'{error}: could not save evidence: {exc}')


def report_quarantine(message):
    with contextlib.suppress(OSError):
        try:
            fd = sys.stderr.fileno()
        except OSError:
            print(message, file=sys.stderr, flush=True)
        else:
            os.write(fd, (str(message) + '\n').encode(errors='replace'))


def assert_shared_idle(source):
    """Wine associates the server socket directory with the prefix device and inode."""
    stat = source.stat()
    server_dir = f'server-{stat.st_dev:x}-{stat.st_ino:x}'
    if f'/{server_dir}/' in Path('/proc/net/unix').read_text():
        raise RuntimeError(f'wineserver for {source} is running; close Wine before copying the private seed')
    for info in Path('/proc').glob('[0-9]*'):
        try:
            if info.stat().st_uid != os.getuid() or not (info / 'comm').read_text().startswith('wineserver'):
                continue
            identity = proc(int(info.name))
            if identity is None or identity[2] == 'Z':
                continue
            env = dict(item.split(b'=', 1) for item in (info / 'environ').read_bytes().split(b'\0') if b'=' in item)
            prefix = Path(os.fsdecode(env.get(b'WINEPREFIX', os.fsencode(source)))).resolve()
            if prefix == source or f'/{server_dir}/' in (info / 'net/unix').read_text():
                raise RuntimeError(f'wineserver for {source} is running (PID {info.name}); close Wine before copying the private seed')
        except (FileNotFoundError, ProcessLookupError):
            continue


def supervise(status_fd, argv):
    # Each command has a subreaper that survives the coordinator and stays in the
    # inventory until every descendant has exited, including double-forked helpers.
    libc = ctypes.CDLL(None, use_errno=True)
    if libc.prctl(36, 1, 0, 0, 0) != 0:  # PR_SET_CHILD_SUBREAPER
        raise OSError(ctypes.get_errno(), 'PR_SET_CHILD_SUBREAPER')
    try:
        status = subprocess.Popen(argv, env=dict(os.environ, OFS_PRIVATE_ROLE='client')).wait()
    except OSError as exc:
        print(exc, file=sys.stderr)
        status = 127
    try:
        os.write(status_fd, f'{status}\n'.encode())
    except BrokenPipeError:
        pass  # An abandoned worker is still recoverable via this supervisor.
    finally:
        os.close(status_fd)
    while True:
        try:
            os.wait()
        except ChildProcessError:
            return 0


class Supervised:
    def __init__(self, process, status_fd):
        self.process = process
        self.status_fd = status_fd
        self.returncode = None

    def poll(self):
        if self.status_fd is not None:
            try:
                data = os.read(self.status_fd, 32)
            except BlockingIOError:
                return None
            self.close()
            if not data:
                raise RuntimeError(f'command supervisor {self.process.pid} exited without a status')
            self.returncode = int(data)
        return self.returncode

    def close(self):
        if self.status_fd is not None:
            os.close(self.status_fd)
            self.status_fd = None


def clean_env(environ=None):
    return {key: value for key, value in (os.environ if environ is None else environ).items()
            if not key.startswith(('P19G', 'BREAK_POOL', 'G3D_BREAK_', 'OFS_PRIVATE_'))
            and key not in {'BREAK_JOBS', 'G3D_PROBE_SOURCE', 'G3D_SRC', 'MAKEFLAGS', 'MFLAGS',
                            'CMAKE_BUILD_PARALLEL_LEVEL', 'OFS_BUILD', 'FS98_DIR'}}


def proc(pid):
    try:
        fields = Path(f'/proc/{pid}/stat').read_text().rsplit(')', 1)[1].split()
        return int(fields[19]), int(fields[1]), fields[0], int(fields[21]) * os.sysconf('SC_PAGE_SIZE')
    except (OSError, ValueError, IndexError):
        return None


def send(pid, start, sig):
    """Open a pidfd before checking identity, so recycling cannot race the signal."""
    try:
        with contextlib.closing(_PidFd(pid)) as handle:
            if (stat := proc(pid)) and stat[0] == start and stat[2] != 'Z':
                signal.pidfd_send_signal(handle.fd, sig)
    except ProcessLookupError:
        pass
    except OSError as exc:
        # pidfd_open says EINVAL, not ESRCH, for a process caught halfway through being reaped; the caller scans again
        if exc.errno != errno.EINVAL or ((stat := proc(pid)) and stat[0] == start and stat[2] != 'Z'):
            raise


class _PidFd:
    def __init__(self, pid):
        self.fd = os.pidfd_open(pid)

    def close(self):
        os.close(self.fd)


def read(path):
    return path.read_bytes().decode('utf-8', errors='replace').replace('\r\n', '\n')


def write_json(path, value):
    temporary = path.with_suffix('.tmp')
    temporary.write_text(json.dumps(value, indent=2) + '\n')
    temporary.replace(path)


def scratch_bytes(root):
    total = 0
    for directory, _, names in os.walk(root):
        for name in names:
            try:
                total += (Path(directory) / name).lstat().st_blocks * 512
            except FileNotFoundError:
                pass
    return total


class Worker:
    """One exclusive lease. Only the lease holder may launch work or clean it up."""

    def __init__(self, path, stop, recover=False, base_env=None):
        self.path = private_path(path)
        self.stop = stop
        self.children = {}
        self.last_disk_sample = -float('inf')
        self.prefix = private_path(self.path / 'prefix')
        self.path.mkdir(parents=True, exist_ok=recover)
        self.lease = private_path(self.path / 'lease').open('a+')
        try:
            fcntl.flock(self.lease, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            self.lease.close()
            raise
        self.inventory = self.path / 'inventory.json'
        self.boot = Path('/proc/sys/kernel/random/boot_id').read_text().strip()
        self.namespace = os.readlink('/proc/self/ns/pid')
        if recover:
            try:
                self.state = json.loads(self.inventory.read_text())
                if self.state['prefix'] != str(self.prefix):
                    raise ValueError('prefix path mismatch')
                if self.state['boot'] == self.boot and self.state.get('namespace', self.namespace) != self.namespace:
                    raise ValueError('worker belongs to a different PID namespace')
            except (OSError, KeyError, ValueError) as exc:
                self.lease.close()
                raise Quarantine(f'{self.path}: cannot verify inventory: {exc}') from exc
        else:
            self.state = dict(boot=self.boot, namespace=self.namespace, token=uuid.uuid4().hex, prefix=str(self.prefix),
                              owner=[os.getpid(), proc(os.getpid())[0]], display=None, processes={},
                              status='active', wine=False, peak_ram=0, peak_scratch=0, start_ns=time.time_ns())
        self.env = clean_env(base_env)
        for key in ('DISPLAY', 'WAYLAND_DISPLAY', 'XAUTHORITY', 'WINELOADER', 'WINESERVER',
                    'WINEDLLOVERRIDES', 'WINEPATH', 'WINECONFIGDIR', 'WINEDEBUG', 'WINEARCH'):
            self.env.pop(key, None)
        self.env.update(WINEPREFIX=str(self.prefix), WINEDEBUG='-all',
                        XDG_CACHE_HOME=str(self.path / 'cache'), XDG_RUNTIME_DIR=str(self.path / 'runtime'))
        self.env[TAG] = self.state['token']
        if self.state['display'] is not None:
            self.env['DISPLAY'] = f":{self.state['display']}"
        self.entry = worker_entry(self.path)
        self.gate = contextlib.ExitStack()
        try:
            self.gate.enter_context(registry_lock('gate', fcntl.LOCK_SH | fcntl.LOCK_NB))
            if not self.entry.exists():
                with self.entry.open('x') as entry:
                    entry.write(str(self.path) + '\n')
        except BaseException:
            self.close()
            raise
        if not recover:
            try:
                (self.path / 'runtime').mkdir(mode=0o700)
                self.persist()
            except BaseException:
                try:
                    self.entry.unlink()
                finally:
                    self.close()
                raise

    def persist(self):
        write_json(self.inventory, self.state)

    def scan(self, measure=True):
        for child in self.children.values():
            child.poll()
        if self.state['boot'] != self.boot:
            return {}
        processes = self.state['processes']
        stats = {}
        for entry in Path('/proc').iterdir():
            if entry.name.isascii() and entry.name.isdecimal():
                if (stat := proc(int(entry.name))) and stat[2] != 'Z':
                    stats[int(entry.name)] = stat
        tracked = {int(pid): record[1] for pid, record in processes.items()
                   if int(pid) in stats and stats[int(pid)][0] == record[0]}
        tracked = self._discover(stats, tracked)
        changed = False
        for pid, role in tracked.items():
            record = [stats[pid][0], role]
            if processes.get(str(pid)) != record:
                processes[str(pid)] = record
                changed = True
        for pid in list(processes):
            if int(pid) not in tracked:
                del processes[pid]
                changed = True
        if measure:
            peak = sum(stats[pid][3] for pid in tracked)
            if peak > self.state['peak_ram']:
                self.state['peak_ram'] = peak
                changed = True
            now = time.monotonic()
            if now - self.last_disk_sample >= 4:
                self.last_disk_sample = now
                disk = scratch_bytes(self.path)
                if disk > self.state['peak_scratch']:
                    self.state['peak_scratch'] = disk
                    changed = True
        if changed:
            self.persist()
        return {pid: (stats[pid][0], role) for pid, role in tracked.items()}

    def _discover(self, stats, known):
        tracked = known.copy()
        marker = f"{TAG}={self.state['token']}".encode()
        for pid in stats.keys() - tracked.keys() - {os.getpid()}:
            try:
                info = Path(f'/proc/{pid}')
                if info.stat().st_uid != os.getuid():
                    continue
                env = (info / 'environ').read_bytes().split(b'\0')
                if marker in env:
                    identity = proc(pid)
                    if not identity or identity[0] != stats[pid][0]:
                        continue
                    name = (info / 'comm').read_text().strip()
                    if b'OFS_PRIVATE_ROLE=supervisor' in env:
                        tracked[pid] = 'supervisor'
                    elif b'OFS_PRIVATE_ROLE=xvfb' in env and name == 'Xvfb':
                        tracked[pid] = 'xvfb'
                    elif name.startswith('wineserver') and b'OFS_PRIVATE_ROLE=drain' not in env:
                        tracked[pid] = 'server'
                    else:
                        tracked[pid] = 'client'
            except (OSError, UnicodeError):
                continue
        changed = True
        while changed:
            changed = False
            for pid, (start, parent, _, _) in stats.items():
                if pid not in tracked and parent in tracked:
                    parent_start = stats[parent][0]
                    before, child, after = proc(parent), proc(pid), proc(parent)
                    if (before and after and before[0] == after[0] == parent_start
                            and child and child[:2] == (start, parent)):
                        tracked[pid] = 'client'
                        changed = True
        return tracked

    def launch(self, argv, role, **kwargs):
        status_fd = None
        if role == 'client':
            status_fd, writer = os.pipe()
            os.set_blocking(status_fd, False)
            argv = [sys.executable, '-B', str(Path(__file__).resolve()), '--supervise', str(writer), *argv]
            kwargs['pass_fds'] = (writer,)
            role = 'supervisor'
        try:
            child = subprocess.Popen(argv, env=dict(self.env, OFS_PRIVATE_ROLE=role), start_new_session=True, **kwargs)
        except BaseException:
            if status_fd is not None:
                os.close(status_fd)
            raise
        finally:
            if status_fd is not None:
                os.close(writer)
        self.children[child.pid] = child
        command = child if status_fd is None else Supervised(child, status_fd)
        try:
            if stat := proc(child.pid):
                self.state['processes'][str(child.pid)] = [stat[0], role]
                self.persist()
        except BaseException:
            if status_fd is not None:
                command.close()
            raise
        return command

    def stop_roles(self, roles, grace, kill_wait=3):
        def targets():
            return {pid: start for pid, (start, role) in self.scan(measure=False).items() if role in roles}

        for sig, duration in ((signal.SIGTERM, grace), (signal.SIGKILL, kill_wait)):
            end = time.monotonic() + duration
            while left := targets():
                for pid, start in left.items():
                    send(pid, start, sig)
                if time.monotonic() >= end:
                    break
                time.sleep(0.05)
            if not left:
                return True
        return not targets()

    def drain(self):
        private_path(self.prefix)
        if not self.state['wine'] or self.state['boot'] != self.boot:
            return True
        end = time.monotonic() + DRAIN_WAIT
        with (self.path / 'drain.log').open('ab') as log:
            waiter = self.launch(['wineserver', '-w'], 'drain', stdout=log, stderr=log)
            while time.monotonic() < end:
                if waiter.poll() is not None:
                    if waiter.returncode != 0:
                        return False
                    if not any(role in ('client', 'server') for _, role in self.scan(measure=False).values()):
                        return True
                time.sleep(0.05)
            self.stop_roles({'drain'}, 0, 1)
        return False

    def cleanup(self, final=True, grace=2):
        """Drain the private server before stopping X. Keep live X and evidence on failure."""
        if self.state['status'] == 'quarantined':
            raise Quarantine(f'{self.path}: worker is quarantined')
        try:
            private_path(self.prefix)
            if not self.stop_roles({'client', 'probe', 'drain'}, grace) or not self.drain():
                raise RuntimeError('private clients did not stop or wineserver did not drain')
            deadline = time.monotonic() + 3
            while any(role == 'supervisor' for _, role in self.scan(measure=False).values()):
                if time.monotonic() >= deadline:
                    raise RuntimeError('command supervisor still has descendants')
                # A supervisor can be between exec and spawning its command when
                # a coordinator is abandoned. Retry until it has reaped the command.
                if not self.stop_roles({'client', 'probe', 'drain'}, 0, 1):
                    raise RuntimeError('command supervisor still has live clients')
                time.sleep(0.05)
            if final and (not self.stop_roles({'xvfb'}, 2, X_STOP_WAIT - 2) or self.scan(measure=False)):
                raise RuntimeError('Xvfb or another owned process did not stop')
            self.state['status'] = 'clean' if final else 'active'
            if final:
                self.state['end_ns'] = time.time_ns()
            self.persist()
            if final:
                self.entry.unlink()
        except Exception as exc:
            self.quarantine(exc)

    def quarantine(self, detail):
        error = Quarantine(f'{self.path}: {detail}')
        self.state.update(status='quarantined', error=str(detail))
        with preserve_quarantine(error):
            self.persist()
        raise error

    def close(self):
        self.lease.close()
        self.gate.close()

    @contextlib.contextmanager
    def lifetime(self):
        try:
            yield self
        finally:
            try:
                if self.state['status'] != 'quarantined':
                    self.cleanup()
            finally:
                self.close()

    def display(self):
        deadline = time.monotonic() + DISPLAY_WAIT
        # a random start keeps concurrent lanes from all probing :200, :201, ... and timing out on collisions
        start = DISPLAY_FIRST + random.randrange(DISPLAY_SPREAD)
        for candidate in [*range(start, 65536), *range(DISPLAY_FIRST, start)]:
            if self.stop.is_set():
                raise Cancelled('display setup interrupted')
            if time.monotonic() >= deadline:
                break
            self.state['display'] = candidate
            self.env['DISPLAY'] = f':{candidate}'
            self.persist()
            fd_read, fd_write = os.pipe()
            try:
                os.set_blocking(fd_read, False)
                with (self.path / 'display.log').open('ab') as log:
                    xserver = self.launch(['Xvfb', f':{candidate}', '-displayfd', str(fd_write), '-nolisten', 'tcp',
                                           '-screen', '0', '640x480x24'],
                                          'xvfb', pass_fds=(fd_write,), stdout=log, stderr=log)
                os.close(fd_write)
                fd_write = None
                response = b''
                while time.monotonic() < deadline and not self.stop.is_set() and xserver.poll() is None:
                    try:
                        response += os.read(fd_read, 32)
                    except BlockingIOError:
                        pass
                    if b'\n' in response:
                        if response.strip() == str(candidate).encode():
                            remaining = min(1, deadline - time.monotonic())
                            probe = self.run(['xdpyinfo', '-display', self.env['DISPLAY']], self.path,
                                             self.path / 'xprobe', max(0, remaining), role='probe')
                            if probe.returncode == 0 and xserver.poll() is None:
                                return
                        break
                    time.sleep(0.04)
            finally:
                os.close(fd_read)
                if fd_write is not None:
                    os.close(fd_write)
            if not self.stop_roles({'xvfb'}, 0, max(0, min(1, deadline - time.monotonic()))):
                raise RuntimeError('failed Xvfb launch did not stop')
        raise RuntimeError(f'no private X display ready within {DISPLAY_WAIT}s')

    def run(self, argv, cwd, evidence, timeout=None, grace=2, role='client', backstop=None, on_poll=None):
        if self.stop.is_set():
            raise Cancelled(f'{self.path}: interrupted before {argv[0]}')
        evidence = Path(evidence)
        evidence.parent.mkdir(parents=True, exist_ok=True)
        path = lambda suffix: evidence.with_name(evidence.name + suffix)
        start = time.time_ns()
        status = process_start = process_end = None
        failure = child = None
        write_json(path('.argv'), list(map(str, argv)))
        try:
            with path('.log').open('wb') as out, path('.err').open('wb') as err:
                process_start = time.time_ns()
                child = self.launch(argv, role, cwd=cwd, stdout=out, stderr=err)
                start_clock = time.monotonic()
                deadline = start_clock + timeout if timeout is not None else float('inf')
                backstop_deadline = start_clock + backstop if backstop is not None else float('inf')
                while child.poll() is None and time.monotonic() < min(deadline, backstop_deadline):
                    if self.stop.wait(0.15):
                        break
                    if on_poll is not None:
                        on_poll()
                    self.scan()
                status = child.poll()
                process_end = time.time_ns()
            if self.stop.is_set() or status in (None, 124):
                status = 124
                if role == 'probe':
                    if not self.stop_roles({'probe'}, 0, 0.2):
                        raise RuntimeError('display probe did not stop')
                else:
                    self.cleanup(final=False, grace=grace)
                if self.stop.is_set():
                    raise Cancelled(f'{self.path}: interrupted during {argv[0]}')
        except BaseException as exc:
            failure = exc
            raise
        finally:
            if isinstance(child, Supervised):
                child.close()
            with preserve_quarantine(failure):
                path('.status').write_text(f'{status}\n')
                write_json(path('.timing.json'), dict(start_ns=start, end_ns=time.time_ns(), status=status,
                                                     process_start_ns=process_start, process_end_ns=process_end,
                                                     worker=str(self.path), error=str(failure) if failure else None))
        self.scan()
        return subprocess.CompletedProcess(argv, status, read(path('.log')), read(path('.err')))

    def setup(self, seed):
        self.display()
        private_path(self.prefix)
        if seed is not None:
            shutil.copytree(private_path(seed), self.prefix, symlinks=True)
            chmod_prefix(self.prefix, writable=True, cancel=self.stop)
        self.state['wine'] = True
        self.persist()
        if seed is None:
            versions = []
            for command in ('wine', 'wineserver'):
                result = self.checked([command, '--version'], self.prefix, command + '-version')
                versions.append(re.search(r'(?im)^wine[- ]([0-9][^\s]*)', result.stdout + result.stderr))
            if not all(versions) or versions[0][1] != versions[1][1]:
                raise RuntimeError(f'{self.path}: could not verify matching Wine and wineserver versions')
        repair_prefix(self.prefix)
        self.checked(['wine', 'reg', 'add', REG_KEY, '/v', REG_VALUE, '/t', 'REG_DWORD', '/d', '0', '/f'],
                     self.prefix / 'drive_c', 'reg-add')
        query = self.checked(['wine', 'reg', 'query', REG_KEY, '/v', REG_VALUE],
                             self.prefix / 'drive_c', 'reg-query')
        if not re.search(r'^\s*ShowCrashDialog\s+REG_DWORD\s+0x0\s*$', query.stdout, re.M):
            raise RuntimeError(f'{self.path}: ShowCrashDialog DWORD 0 was not verified')
        if not self.drain():
            self.quarantine('initial wineserver drain failed')
        repair_prefix(self.prefix)

    def checked(self, argv, cwd, name, timeout=120, **kwargs):
        result = self.run(argv, cwd, self.path / name, timeout, **kwargs)
        if result.returncode:
            raise RuntimeError(f'{self.path}: {name} exited {result.returncode}')
        return result


def repair_prefix(prefix):
    """Wine populates host shell folders and drive links during wineboot."""
    for directory, dirs, files in os.walk(prefix):
        for name in dirs + files:
            link = Path(directory) / name
            if not link.is_symlink():
                continue
            target = link.resolve()
            if target.is_relative_to(prefix):
                if os.path.isabs(os.readlink(link)):
                    link.unlink()
                    link.symlink_to(os.path.relpath(target, link.parent))
            else:
                is_dir = link.is_dir()
                link.unlink()
                if is_dir and link.parent != prefix / 'dosdevices':
                    link.mkdir()
    c_drive = prefix / 'dosdevices/c:'
    if not c_drive.is_symlink() or os.readlink(c_drive) != '../drive_c':
        if c_drive.is_symlink():
            c_drive.unlink()
        c_drive.symlink_to('../drive_c')


def chmod_prefix(prefix, writable, cancel=None):
    for directory, dirs, files in os.walk(prefix):
        if cancel is not None and cancel.is_set():
            raise Cancelled('prefix copy interrupted')
        for path in [Path(directory), *(Path(directory) / file for file in files)]:
            if not path.is_symlink():
                mode = path.stat().st_mode
                path.chmod(mode | 0o200 if writable else mode & ~0o222)


def copy_tree(source, root, bin_paths):
    def ignore(folder, names):
        return COPY_EXCLUDE.intersection(names) if Path(folder) == source else set()

    shutil.copytree(source, root, symlinks=True, ignore=ignore)
    for directory, directories, files in os.walk(root):
        for name in directories + files:
            link = Path(directory) / name
            if link.is_symlink() and not link.resolve().is_relative_to(root):
                raise RuntimeError(f'copied tree contains an external link: {link}')
    for name in ('orig', 'cd'):
        if (source / name).exists():
            (root / name).symlink_to((source / name).resolve(), target_is_directory=True)
    for name in bin_paths:
        staged = source / 'bin' / name
        target = root / 'bin' / name
        target.parent.mkdir(parents=True, exist_ok=True)
        if staged.is_dir():
            shutil.copytree(staged, target)
        else:
            shutil.copy2(staged, target)


def discard_payload(worker):
    if worker.state['status'] != 'clean':
        raise Quarantine(f'{worker.path}: cannot discard an active private prefix')
    if worker.prefix.exists():
        chmod_prefix(worker.prefix, writable=True)
        shutil.rmtree(worker.prefix)
    for name in ('cache', 'runtime'):
        directory = worker.path / name
        if directory.is_dir():
            shutil.rmtree(directory)


def verify_seed(prefix):
    prefix = private_path(prefix)
    inventory = json.loads((prefix.parent / 'inventory.json').read_text())
    if (inventory['prefix'] != str(prefix) or inventory['status'] != 'clean'
            or inventory.get('seed_source') != str(shared_prefix().resolve())
            or prefix.stat().st_mode & 0o222
            or not re.search(r'^\s*ShowCrashDialog\s+REG_DWORD\s+0x0\s*$',
                             read(prefix.parent / 'reg-query.log'), re.M)):
        raise RuntimeError(f'{prefix}: expected a drained, frozen copy of ~/.wine with ShowCrashDialog=0')
    return prefix


def seed(path, stop):
    worker = Worker(path, stop)
    with worker.lifetime():
        source = shared_prefix().resolve(strict=True)
        assert_shared_idle(source)
        lock_path = registry().parent / 'wine.lock'
        with lock_path.open('r' if lock_path.exists() else 'a') as lock:
            try:
                fcntl.flock(lock, fcntl.LOCK_SH | fcntl.LOCK_NB)
            except BlockingIOError as exc:
                raise RuntimeError(f'{lock_path} is held; cannot copy {source} for the private seed') from exc
            assert_shared_idle(source)
            worker.checked(['cp', '-a', '--reflink=auto', '--', str(source), str(worker.prefix)],
                           worker.path, 'copy-seed', timeout=None, on_poll=lambda: assert_shared_idle(source))
            assert_shared_idle(source)
        worker.state['seed_source'] = str(source)
        worker.setup(None)
    chmod_prefix(worker.prefix, writable=False)
    return verify_seed(worker.prefix)


def recover(path):
    try:
        worker = Worker(path, threading.Event(), recover=True)
    except ValueError as exc:
        raise Quarantine(f'{path}: unsafe recovery path: {exc}') from exc
    try:
        if worker.state['status'] != 'clean':
            worker.state['status'] = 'active'
            worker.cleanup()
        else:
            worker.entry.unlink()
    finally:
        worker.close()


def require_idle(directory):
    for inventory in Path(directory).rglob('inventory.json'):
        if json.loads(inventory.read_text())['status'] != 'clean':
            raise Quarantine(f'{inventory.parent}: private lease is active, abandoned or quarantined')
        with (inventory.parent / 'lease').open('r') as lock:
            try:
                fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
            except BlockingIOError as exc:
                raise Quarantine(f'{inventory.parent}: private lease is held') from exc


def preflight():
    for name in ('wine', 'wineserver', 'cp', 'Xvfb', 'xdpyinfo', 'setarch', 'cmake',
                 'i686-w64-mingw32-gcc', 'i686-w64-mingw32-windres'):
        if shutil.which(name) is None:
            raise RuntimeError(f'missing prerequisite: {name}')
    with contextlib.closing(_PidFd(os.getpid())):
        pass
    subprocess.run(['setarch', '-R', 'true'], check=True)
    help_text = subprocess.run(['Xvfb', '-help'], capture_output=True, text=True).stderr
    if '-displayfd' not in help_text:
        raise RuntimeError('Xvfb lacks -displayfd')


def self_test():
    """Real X servers and procfs ownership, with all Wine commands stubbed."""
    import stat
    from unittest.mock import patch

    def script(path, source):
        path.write_text('#!/bin/sh\nset -eu\n' + source + '\n')
        path.chmod(stat.S_IRWXU)

    with tempfile.TemporaryDirectory(prefix='private-workers-test-') as tmp:
        root = Path(tmp)
        shims = root / 'shims'
        shims.mkdir()
        trap = root / 'banned'
        env = dict(os.environ, PATH=f'{shims}:{os.environ["PATH"]}', TRAP=str(trap),
                   DISPLAY=':0', WINEPREFIX=str(root / 'unrelated-prefix'))
        script(shims / 'wineserver', '''
case "$WINEPREFIX" in */prefix) ;; *) echo bad-prefix >> "$TRAP"; exit 99;; esac
if [ "$1" = --version ]; then echo wine-9.0; exit 0; fi
[ "$#" = 1 ] && [ "$1" = -w ] || { echo "$*" >> "$TRAP"; exit 99; }
[ ! -e "$WINEPREFIX/fail-drain" ]
''')
        script(shims / 'wine', '''
[ -z "${WINEARCH+x}" ]
case "$1 ${2:-}" in
  "--version ") echo wine-9.0;;
  "reg add") [ "$9" = 0 ]; touch "$WINEPREFIX/registry-zero";;
  "reg query") [ -f "$WINEPREFIX/registry-zero" ]; printf '    ShowCrashDialog    REG_DWORD    0x0\\r\\n';;
  *) exit 99;;
esac
''')
        for name in ('pkill', 'pgrep'):
            script(shims / name, 'echo "$0 $*" >> "$TRAP"; exit 99')
        shared = root / '.wine'
        (shared / 'drive_c').mkdir(parents=True)
        (shared / 'dosdevices').mkdir()
        (shared / 'dosdevices/c:').symlink_to('../drive_c')
        (shared / 'dosdevices/z:').symlink_to('/')
        (shared / 'drive_c/external').symlink_to('/')
        (shared / 'drive_c/installed').write_text('copied input')
        (shared / 'user.reg').write_text('ShowCrashDialog=1')
        stop = threading.Event()
        sentinel = subprocess.Popen(['sleep', '120'], start_new_session=True)
        identity = proc(sentinel.pid)[0]
        try:
            mod = sys.modules[__name__]
            with patch.dict(os.environ, dict(env, WINEARCH='win32'), clear=True), \
                    patch.object(mod, 'account_home', return_value=root):
                fake_server = """import ctypes, time
ctypes.CDLL(None).prctl(15, b'wineserver-test', 0, 0, 0)
print('ready', flush=True)
time.sleep(50)
"""
                with subprocess.Popen([sys.executable, '-c', fake_server], env=dict(env, WINEPREFIX=str(shared)),
                                      stdout=subprocess.PIPE, text=True) as busy:
                    busy_start = proc(busy.pid)[0]
                    try:
                        assert busy.stdout.readline().strip() == 'ready'
                        try:
                            seed(root / 'busy-seed', stop)
                        except RuntimeError as exc:
                            assert 'wineserver' in str(exc) and str(shared) in str(exc)
                            assert not (root / 'busy-seed/prefix').exists()
                        else:
                            raise AssertionError('copied a busy shared prefix')
                        assert busy.poll() is None
                    finally:
                        send(busy.pid, busy_start, signal.SIGTERM)
                seed_prefix = seed(root / 'seed', stop)
                assert (seed_prefix / 'drive_c/installed').read_text() == 'copied input'
                assert (shared / 'user.reg').read_text() == 'ShowCrashDialog=1'
                assert not (shared / 'registry-zero').exists()
                assert (seed_prefix / 'registry-zero').is_file()
                assert not seed_prefix.stat().st_mode & 0o222
                assert not (seed_prefix / 'dosdevices/z:').is_symlink()
                assert not (seed_prefix / 'drive_c/external').is_symlink()
                x = Worker(root / 'sentinel-x', stop)
                with x.lifetime():
                    x.display()
                    assert x.state['display'] >= DISPLAY_FIRST
                    sentinel_display = x.env['DISPLAY']
                    w = Worker(root / 'normal', stop)
                    with w.lifetime():
                        w.setup(seed_prefix)
                        assert w.env['DISPLAY'] != sentinel_display
                        assert w.prefix.stat().st_mode & 0o200
                        assert w.run(['sleep', '50'], root, w.path / 'timeout', .1, grace=.1).returncode == 124
                        assert w.run(['sh', '-c', 'exit 124'], root, w.path / 'watchdog').returncode == 124
                        assert w.run(['true'], root, w.path / 'reuse').returncode == 0
                        with subprocess.Popen(['sleep', '50'], env=dict(env, WINEPREFIX=str(w.prefix))) as unrelated:
                            assert unrelated.pid not in w.scan()
                            unrelated_start = proc(unrelated.pid)[0]
                            w.cleanup(final=False)
                            assert unrelated.poll() is None
                            with patch.object(os, 'pidfd_open', side_effect=OSError(errno.EINVAL, 'being reaped')):
                                send(unrelated.pid, unrelated_start - 1, signal.SIGTERM)
                                try:
                                    send(unrelated.pid, unrelated_start, signal.SIGTERM)
                                except OSError:
                                    pass
                                else:
                                    raise AssertionError('EINVAL ignored for a live process')
                            send(unrelated.pid, unrelated_start, signal.SIGTERM)
                        detached = w.run([sys.executable, '-c', '''
import os
if os.fork() == 0:
    os.setsid()
    if os.fork() == 0:
        print(os.getpid(), flush=True)
        os.execve('/usr/bin/sleep', ['sleep', '50'], {})
'''], root, w.path / 'detached')
                        detached_pid = int(detached.stdout)
                        assert detached_pid in w.scan(), 'detached descendant missing from inventory'
                        try:
                            with locked_phase():
                                pass
                        except Quarantine:
                            pass
                        else:
                            raise AssertionError('locked barrier admitted an active worker')
                    require_idle(w.path)
                    assert not w.scan(), 'owned detached client survived cleanup'

                    interrupted = Worker(root / 'interrupted', stop)
                    with contextlib.suppress(Cancelled):
                        with interrupted.lifetime():
                            interrupted.display()
                            stop.set()
                            interrupted.setup(seed_prefix)
                    stop.clear()
                    assert interrupted.state['status'] == 'clean' and not interrupted.scan()

                    w = Worker(root / 'cancelled', stop)
                    timer = threading.Timer(.25, stop.set)
                    timer.start()
                    try:
                        with contextlib.suppress(Cancelled), w.lifetime():
                            w.run(['sh', '-c', 'sleep 50 & wait'], root, w.path / 'cancel', grace=.1)
                    finally:
                        timer.join()
                        stop.clear()
                    assert w.state['status'] == 'clean' and not w.scan()

                    bad = root / 'bad'
                    bad.mkdir()
                    script(bad / 'xdpyinfo', 'exit 1')
                    w = Worker(root / 'bad-readiness', stop, base_env=dict(env, PATH=f'{bad}:{env["PATH"]}'))
                    with patch.object(sys.modules[__name__], 'DISPLAY_WAIT', .6):
                        try:
                            with w.lifetime():
                                w.display()
                        except RuntimeError as exc:
                            assert 'no private X display ready' in str(exc), exc
                        else:
                            raise AssertionError('failed probe admitted an X server')
                    assert not w.scan() and w.state['status'] == 'clean'

                    w = Worker(root / 'quarantine', stop)
                    try:
                        with w.lifetime():
                            w.setup(seed_prefix)
                            (w.prefix / 'fail-drain').touch()
                    except Quarantine as exc:
                        assert str(w.path) in str(exc)
                    else:
                        raise AssertionError('failed drain was accepted')
                    assert w.state['status'] == 'quarantined' and w.scan()
                    try:
                        require_idle(w.path)
                    except Quarantine:
                        pass
                    else:
                        raise AssertionError('locked barrier admitted a quarantined worker')
                    (w.prefix / 'fail-drain').unlink()
                    recover(w.path)
                    assert json.loads(w.inventory.read_text())['status'] == 'clean'

                    # The saved PID deliberately names a live unrelated process with a different birth time.
                    abandoned = Worker(root / 'abandoned', stop)
                    abandoned.display()
                    owned = abandoned.launch(['sleep', '50'], 'client')
                    supervisor = next(iter(abandoned.children.values()))
                    abandoned.state['processes'][str(sentinel.pid)] = [identity - 1, 'client']
                    abandoned.persist()
                    try:
                        recover(abandoned.path)
                    except BlockingIOError:
                        pass
                    else:
                        raise AssertionError('recovery acquired a held lease')
                    abandoned.close()
                    recover(abandoned.path)
                    supervisor.wait(timeout=1)
                    owned.close()
                    assert json.loads(abandoned.inventory.read_text())['status'] == 'clean'
                    assert sentinel.poll() is None
                    assert subprocess.run(['xdpyinfo', '-display', sentinel_display], env=x.env,
                                          stdout=subprocess.DEVNULL, check=False).returncode == 0
                    assert not trap.exists()
                stranded = Worker(root / 'other-output' / 'full-scratch', stop)
                stranded.display()
                with patch.object(stranded, 'drain', return_value=False), patch.object(
                        stranded, 'persist', side_effect=OSError(errno.ENOSPC, 'test disk full')):
                    try:
                        with stranded.lifetime():
                            pass
                    except Quarantine as exc:
                        assert str(stranded.path) in str(exc)
                    else:
                        raise AssertionError('ENOSPC replaced quarantine')
                assert worker_entry(stranded.path).is_file()
                try:
                    with locked_phase():
                        pass
                except Quarantine as exc:
                    assert str(stranded.path) in str(exc)
                else:
                    raise AssertionError('gate admitted a quarantined worker in another output')
                nested = stranded.path / 'prefix'
                nested.symlink_to(shared)
                try:
                    recover(stranded.path)
                except Quarantine as exc:
                    assert 'unsafe recovery path' in str(exc)
                else:
                    raise AssertionError('recovery accepted a prefix symlink')
                nested.unlink()
                recover(stranded.path)
                assert not worker_entry(stranded.path).exists()
                for bad in (shared, shared / 'new', root / 'alias'):
                    if bad.name == 'alias':
                        bad.symlink_to(root / 'another-scratch')
                    try:
                        private_path(bad)
                    except ValueError:
                        pass
                    else:
                        raise AssertionError(f'accepted unsafe scratch {bad}')
                with locked_phase():
                    pass

                # The first snapshot says the child belonged to the recorded PID,
                # but the current parent is a different instance.
                probe = Worker(root / 'birth-race', stop)
                with probe.lifetime():
                    stats = {991001: (100, 1, 'S', 0), 991002: (101, 991001, 'S', 0)}
                    with patch.object(mod, 'proc', side_effect=lambda pid: (110, 1, 'S', 0)
                                      if pid == 991001 else stats[pid]):
                        assert probe._discover(stats, {991001: 'client'}) == {991001: 'client'}

                with Budget(root) as first, Budget(root) as second, patch.object(mod, 'capacity') as cap:
                    cap.return_value = (2, 2, 2)
                    assert first.fit(1, root, reserve=True)[0] == 1
                    assert second.fit(2, root, reserve=True)[0] == 1
                    with Budget(root, first.fd) as child:
                        assert child.fit(1, root)[0] == 1
                    cap.return_value = (1, 1, 1)
                    assert first.fit(2, root, reserve=True)[0] == 0
                chmod_prefix(seed_prefix, writable=True)
        finally:
            send(sentinel.pid, identity, signal.SIGTERM)
            sentinel.wait(timeout=3)
    assert capacity(12, Path('.'), 16 * GIB, 40 * GIB)[:2] == (2, 2)
    assert capacity(12, Path('.'), 16 * GIB, 13 * GIB)[0] == 0
    assert capacity(12, Path('.'), 8 * GIB, 40 * GIB)[0] == 0
    print('private_workers self-test: OK')


def main():
    if sys.argv[1:2] == ['--supervise']:
        return supervise(int(sys.argv[2]), sys.argv[3:])
    parser = argparse.ArgumentParser(description=__doc__)
    actions = parser.add_mutually_exclusive_group(required=True)
    actions.add_argument('--self-test', action='store_true')
    actions.add_argument('--recover', type=Path, metavar='WORKER')
    args = parser.parse_args()
    try:
        if args.self_test:
            self_test()
        else:
            recover(args.recover)
    except Quarantine as error:
        report_quarantine(error)
        return 3
    except OSError as error:
        print(error, file=sys.stderr)
        return 2
    return 0


if __name__ == '__main__':
    sys.exit(main())
