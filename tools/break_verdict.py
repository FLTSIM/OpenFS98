"""Strict verdicts for the Python break runners (Cleanup 5a).

A mutant is judged from one harness invocation: its exit status and the terminal comparison record the harness itself
prints, as a whole line.  Import-safe (no files, no processes), so check_break_verdicts.py exercises the very functions
the live runners call.  `lane(site, **params)` is the decision; the runners keep their own builds, timeouts, cleanup
and baseline gates.

A catch needs ALL of: exit 1; a whole-line record of the selected lane (with a positive count where the record carries
one); no fatal diagnostic (fault, fixture failure, guard, watchdog) in either stream, even alongside a valid record.
A declared equivalent needs exit 0, a whole-line completed zero-difference record and no fatal diagnostic.
Whatever cannot be told from a fixture failure by the text the harness prints today is left uncredited (docs 5d).
"""
import sys
sys.dont_write_bytecode = True
import re

HEX = r'[0-9a-f]+'
HEXP = r'(?:0|0x[0-9a-f]+)'     # C's %#x: zero prints without the prefix
NUM = r'-?\d+'

# Harness-level fatal diagnostics.  Compared exception outcomes are lowercase `fault code=` / ` FAULT(av)` inside side
# logs and never match these anchored forms.
FATAL = [re.compile(p) for p in (
    r'(?:UNEXPECTED )?(?:[A-Za-z_]+ )*FAULT (?:(?:scenario|side|case)=|[0-9a-f]+ at ).*',   # incl. MPCHAT UI `FAULT case=`, WORLD lifetime `FAULT <code> at`
    r'[A-Z_ ]+ UI FAIL .*',
    r'.*\bfixture (?:failed|failure|self-check failed|witness failed|branch self-check failed)\b.*',
    r'fixture guard (?:damaged|changed).*',
    r'(?:list )?guard changed',
    r'trailing guard.*',
    r'worker fixture .*',
    r'cannot (?:enter|resolve) fixture root',
    r'MP_DIALOG UI FAULT .*',
    r'gauge fault .*',
    r'gauge ABI check failed',
    r'cannot (?:load|reserve) .*',
    r'hostdiff: (?:the real host called|a fatal message box|fault |heap damaged).*',
    r'MULTIP fault .*',
    r'fault scenario \d+ side \d+ .*',
    r'unexpected (?:import|numeric import|nested dialog|dialog answer|WinHelp call|simulator service|MPCHAT registry|'
    r'HOST string request|modeled HOST service|close state).*',
    r'TIMEOUT .*',
    r'SIM1 exception=.*',
)]
WATCHDOG = re.compile(r'timeout')       # a standalone watchdog line in a side log (HOST runtime, SIM1R)


def _lines(*streams):
    out = []
    for text in streams:
        if isinstance(text, (bytes, bytearray)):
            text = text.decode('utf-8', 'replace')
        out.extend(line.rstrip('\r') for line in (text or '').splitlines())
    return out


def fatal(*streams, watchdog=False):
    """True when either stream holds a fatal diagnostic (and, if `watchdog`, a standalone `timeout` side-log line)."""
    for line in _lines(*streams):
        if any(p.fullmatch(line) for p in FATAL) or (watchdog and WATCHDOG.fullmatch(line)):
            return True
    return False


class Lane:
    """records: regexes (fullmatch per line); a group named `n` is the difference count and must be positive.
    clean: regexes of the completed zero-difference record.  vetoes: extra line regexes that void a catch."""
    def __init__(self, records, clean=(), vetoes=(), watchdog=False, require=()):
        self.records = [re.compile(r) for r in records]
        self.clean_records = [re.compile(r) for r in clean]
        self.vetoes = [re.compile(r) for r in vetoes]
        self.watchdog = watchdog
        self.require = [re.compile(r) for r in require]

    def _vetoed(self, lines):
        return fatal(*lines, watchdog=self.watchdog) or any(v.fullmatch(l) for l in lines for v in self.vetoes)

    def _record(self, lines):
        for line in lines:
            for rx in self.records:
                m = rx.fullmatch(line)
                if m and ('n' not in rx.groupindex or int(m.group('n')) > 0):
                    return True
        return False

    def caught(self, rc, out='', err=''):
        lines = _lines(out, err)
        return (rc == 1 and not self._vetoed(lines) and self._record(lines) and
                all(any(r.fullmatch(l) for l in lines) for r in self.require))

    def clean(self, rc, out='', err=''):
        lines = _lines(out, err)
        return (rc == 0 and not self._vetoed(lines) and
                any(r.fullmatch(l) for l in lines for r in self.clean_records) and
                all(any(r.fullmatch(l) for l in lines) for r in self.require))

    def word(self, rc, out='', err='', declared_equivalent=False):
        """caught / equivalent / MISSED / CRASHED (exit N), the words the runners print."""
        if self.caught(rc, out, err):
            return 'caught'
        if self.clean(rc, out, err):
            return 'equivalent' if declared_equivalent else 'MISSED'
        return 'CRASHED (exit %s)' % rc


def summary(prefix, count=True):
    """`<prefix>: [N scenarios, ]D differ` : harness summary line (hostdiff, windowdiff, ..., maindiff <suite>)."""
    body = r'\d+ scenarios, ' if count else ''
    return Lane([r'%s: %s(?P<n>\d+) differ' % (re.escape(prefix), body)], [r'%s: %s0 differ' % (re.escape(prefix), body)])


def _scenario(prefix, fields, ops='operation'):
    return r'%sDIFFER scenario=\d+ %s=\d+ %s' % (prefix, ops, fields)


# --- WORLD guarded harnesses: the scenario record of each lane -------------------------------------------------------
_WORLD_CORE = _scenario('', 'throw=\\d+')
_WORLD_LIFE = _scenario('', 'throw=\\d+ seed=' + HEX)
_WORLD_PFX = {'AIRPORT': ('operation', ''), 'FACILITIES': ('operation', ''),
              'CACHE': ('op', r' string\.live=\d+/\d+'), 'FILES': ('op', r' string\.live=\d+/\d+'),
              'LIST': ('op', r' string\.live=\d+/\d+'), 'POSITION': ('op', r' string\.live=\d+/\d+'),
              'PRIORITY': ('op', r' string\.live=\d+/\d+')}


def _prefixed(p):
    ops, tail = _WORLD_PFX[p]
    return r'%s DIFFER scenario=\d+ %s=\d+ throw=\d+%s' % (p, ops, tail)


# --- WORLD native UI -------------------------------------------------------------------------------------------------
# Candidate checks: the harness exits s_side ? 1 : 2, so exit 1 names the replacement.  The paired record needs no side.
# Everything else that exits 1 for either side (close, deletion, lifetime, font cleanup without `side=1`) is uncredited.
NATIVE_CANDIDATE = {
    'ADVANCED': ('missing Add/Delete callbacks', 'cloud conversion witness', 'raw checkbox witness', 'error seen=',
                 'close step=', 'tab close', 'answer step=', 'deletes kind='),
    'COMPLEXITY': ('collected checkbox', 'collected selection'),
    'COPY': ('row witness', 'rejection side=', 'answer/mode', 'collect check', 'collect selection'),
    'DYNAMIC': ('rejected accept', 'collected checkbox', 'collected selection'),
    'TIME': ('combo count', 'combo binding', 'initial raw check', 'rejection seen=', 'tab close count=', 'answer/mode'),
    'WAREAS': ('edit label binding', 'heading style', 'owner replacement at acceptance', 'notify deletion'),
    'WEATHER': ('count side=', 'binding', 'initial enable witness', 'selection enable', 'answer/mode/callback', 'collect'),
}


class NativeLane(Lane):
    """`<P> UI DIFFER ...` of a WORLD native harness.  Credited: the paired cycle/case/step record, any record that
    names the candidate side (`side=1`), and the exit-1 candidate checks.  Vetoed: ownership (either side may exit 1),
    anything that names the retail side (`side=0`)."""
    def __init__(self, prefix):
        self.prefix = prefix
        p = re.escape(prefix)
        records = [p + r' UI DIFFER cycle=\d+ case=\d+ step=\d+ state=\d+ controls=\d+ (?:callbacks|logs)=\d+(?: pixels=\S+)?',
                   p + r' UI DIFFER .*\bside=1\b.*']
        records += [p + r' UI DIFFER ' + re.escape(label) + r'.*' for label in NATIVE_CANDIDATE.get(prefix, ())]
        vetoes = [r'[A-Z]+ UI DIFFER ownership.*', r'[A-Z]+ UI DIFFER .*\bside=0\b.*']
        super().__init__(records, [], vetoes)


_INIT = r'%s DIFFER case=(\d+) retail=(.*) ours=(.*) expected=(.*)'


def _init_records(lines, prefix):
    rx = re.compile(_INIT % re.escape(prefix))
    return [m for m in (rx.fullmatch(l) for l in lines) if m]


def init_bad(lines, prefix):
    """A retail transcript that is not the expected one voids the catch."""
    return any(m.group(2) != m.group(4) for m in _init_records(lines, prefix))


def init_candidate(lines, prefix):
    return any(m.group(2) == m.group(4) and m.group(3) != m.group(2) for m in _init_records(lines, prefix))


class UiLane(Lane):
    """A native UI harness: the selected UI record (and optional witness lines), or the module-init record with
    retail=expected and ours!=retail.  `witness` is a regex a whole line must match ('' = the UI record itself)."""
    def __init__(self, records, init_prefix='INIT', vetoes=(), witness=None):
        super().__init__(records, [], vetoes)
        self.init_prefix = init_prefix
        self.witness = witness

    def caught(self, rc, out='', err='', witness=None):
        lines = _lines(out, err)
        if rc != 1 or self._vetoed(lines) or init_bad(lines, self.init_prefix):
            return False
        witness = witness if witness is not None else self.witness
        witness = {'first pixel difference': r'first pixel difference byte=\d+ values=\d+/\d+'}.get(witness, witness)
        if witness == 'INIT DIFFER' or witness == self.init_prefix + ' DIFFER':
            return init_candidate(lines, self.init_prefix)
        if witness:
            return self._record(lines) and any(re.fullmatch(witness, l) for l in lines)
        return self._record(lines) or init_candidate(lines, self.init_prefix)


# --- gauges ----------------------------------------------------------------------------------------------------------
class GaugeLane(Lane):
    """allgaugesdiff: `<G> fn <rva> case <N> mismatch: ...` or `<G> initial image/resource mismatch` with a paired
    `<G> fn ... data+0x..: a != b` witness.  The bare initial line also covers the same-module guard: uncredited."""
    def __init__(self, gauge):
        g = '(?i:%s)' % re.escape(gauge)
        super().__init__([],
                         [g + r': \d+ entries, \d+ vectors, \d+ PANELS calls, image/text/bitmaps/FP flags match'], [])
        self.gauge = gauge
        self.initial = re.compile(g + r' initial image/resource mismatch')
        self.data = re.compile(g + r' fn 0x[0-9a-f]+ case \d+ data\+%s: %s != %s' % (HEXP, HEXP, HEXP))
        # the function record also fires on a retail stack failure with nothing printed to tell it from ours: credit it
        # only when a printed pair differs (eax, fp value, fp status or call count), or a paired data line says so
        self.fn = re.compile(g + r' fn 0x[0-9a-f]+ case \d+ mismatch: eax (%s)/(%s) fp (%s):(%s)/(%s):(%s) '
                             r'status (%s)/(%s) calls (\d+)/(\d+)' % ((HEX,) * 8))

    def caught(self, rc, out='', err=''):
        lines = _lines(out, err)
        if rc != 1 or self._vetoed(lines):
            return False
        data = any(self.data.fullmatch(l) for l in lines)
        for l in lines:
            m = self.fn.fullmatch(l)
            if m and any(m.group(i) != m.group(i + 1) for i in (1, 3, 5, 7, 9)):
                return True
        return data and any(self.initial.fullmatch(l) or self.fn.fullmatch(l) for l in lines)


# --- HG2D --------------------------------------------------------------------------------------------------------------
# hg2d_software_contract_suite.inc: directed vector name -> parent suite (checked against the .inc by check_break_verdicts)
HG2D_VECTORS = {
    'nop-flags-registers-cleanup': 'drawing', 'software-primitives': 'drawing', 'gouraud-flat-span': 'gouraud',
    'solid-blit-nine-arguments': 'blits', 'disc-radius-zero': 'discs', 'vertex-ecx-upper': 'polygons',
    'matrix-ordinary-64': 'projective', 'matrix-flat-68': 'projective', 'fog-row-15-retains-scratch': 'projective_fog',
    'plane-walker-60': 'projective_plane', 'plane-walker-flat-64': 'projective_plane',
    'plane-scanner-64': 'projective_plane', 'plane-scanner-pair-68': 'projective_plane',
    'plane-scanner-flat-72': 'projective_plane', 'affine-fallback-rotation-and-scratch': 'affine',
    'shaded-fallback-rotation-and-scratch': 'perspective_fill', 'optimized-ordinary-40': 'optimized',
    'optimized-flat-44': 'optimized', 'affine-to-shaded-row-16': 'perspective_fill',
}
HG2D_COLOUR = ('colour fixtures', 'colours', 'palette layout')   # hg2d_palette_suite.inc; run under colours / palette
HG2D_TEXTURE_COLOURS = ('textures,colours',)


def hg2d_names(suite):
    names = {suite} | {v for v, parent in HG2D_VECTORS.items() if parent == suite}
    if suite in ('colours', 'palette', 'textures,colours'):
        names |= set(HG2D_COLOUR)
    if suite == 'textures,colours':
        names |= {'textures', 'palette'}
    return names


def hg2d(suite):
    names = '|'.join(re.escape(n) for n in sorted(hg2d_names(suite), key=len, reverse=True))
    return Lane([r'(?:%s) scenario \d+ step \d+ differs: (?:mip heap|eax %s/%s events %s/%s|.+ %s expected %s)' %
                 (names, HEX, HEX, HEX, HEX, HEX, HEX),
                 r'drawing scenario \d+ step \d+ slot %s differs: register \d+ %s/%s' % (HEX, HEX, HEX),   # hg2d_draw_suite.inc's helper, hardcoded prefix, shared by every suite that draws
                 r'device_upload differs: scenario \d+ operation \d+ surface \d+ pixel \+%s, %s != %s' % (HEX, HEX, HEX)
                 if suite == 'device_upload' else r'(?!)',
                 r'registers: HG2D (?:init|deinit|slot) %s, ours, .*' % HEX],                  # regslots.h, Story 1.9j5b1
                vetoes=[r'fixture failed.*', r'regslots: .*'])


# --- the lane registry ---------------------------------------------------------------------------------------------------
_EVENTS_OP = r'DIFFER scenario=\d+ op=\d+ \(.*\) throw=\d+ seed=%s script=\d+ returns=%s/%s' % (HEX, NUM, NUM)
_RVA_OP = r'DIFFER scenario=\d+ op=\d+ \(.*, (?:0x%s|0)\) seed=%s' % (HEX, HEX)

STATIC = {
    'alerts_events': Lane([r'DIFFER scenario=\d+ seed=%s entry=%s' % (HEX, NUM)]),
    'alerts_objects': Lane([r'DIFFER scenario=\d+ seed=%s operation=\d+' % HEX]),
    'flights': Lane([_EVENTS_OP]),
    'help_events': Lane([_EVENTS_OP]),
    'options': Lane([_EVENTS_OP]),
    'sim_events': Lane([r'DIFFER scenario=\d+ op=\d+ \(.*\) kind=\d+ throw=\d+ seed=%s result=%s/%s' % (HEX, NUM, NUM)]),
    'simsui': Lane([_RVA_OP], watchdog=True),
    'views_events': Lane([r'DIFFER scenario=\d+ seed=%s operation=\d+ return=%s/%s' % (HEX, NUM, NUM)]),
    'host_rt': Lane([_RVA_OP], [r'HOST runtime: \d+ scenarios, \d+ operations, \d+ comparisons, 0 differ; seed=%s '
                                r'faults=\d+ timeouts=\d+ .*' % HEX], watchdog=True),
    'sim1r': Lane([_RVA_OP], [r'SIM1: \d+ scenarios, \d+ operations, \d+ comparisons, 0 differ; seed=%s .*' % HEX],
                  watchdog=True),
    'host': summary('hostdiff', count=False),
    'window': summary('windowdiff'), 'winmsg': summary('winmsgdiff'), 'reality': summary('realitydiff'),
    'demo': summary('demodiff'), 'booster': Lane([r'boosterdiff: \d+ scenarios, (?P<n>\d+) differ', r'directed: 9 vectors run of 9, (?P<n>\d+) differ'],
                                             [r'boosterdiff: \d+ scenarios, 0 differ']),
    'analysis': summary('analysisdiff'), 'mpchat': summary('mpchatdiff'), 'controls': summary('controlsdiff'),
    'g3d': summary('g3ddiff'), 'ftol': summary('ftoldiff'), 'mfc': summary('mfcdiff'),
    'fe': Lane([r'\d+ scenarios, (?P<n>\d+) differ'], [r'\d+ scenarios, 0 differ']),
    'chain': Lane([r'\d+ scenarios, (?P<n>\d+) differ'], [r'\d+ scenarios, 0 differ']),
    'slew': Lane([r'(?P<n>\d+)/\d+ vectors differ'], [r'0/\d+ vectors differ']),
    'fegrid': Lane([r'FE grid: \d+ comparisons, (?P<n>\d+) mismatches'], [r'FE grid: \d+ comparisons, 0 mismatches']),
    'regs': Lane([r'registers: (?P<n>\d+) differ', r'directed \+0x18: 3 paths, (?P<n>\d+) differ'], [r'registers: 0 differ'],
                 vetoes=[r'regslots: .*', r'directed \+0x18, [a-z ]*, retail: .*']),
    'gauges': Lane([r'scenario \d+ op \d+ side 1 callback mismatch',
                    r'scenario \d+ op \d+ \.data\+%s: %s != %s' % (HEXP, HEXP, HEXP),
                    r'clamp mismatch: .*'],
                   vetoes=[r'scenario \d+ op \d+ side 0 callback mismatch', r'cannot load .*', r'gauge ABI check failed',
                           r'cannot reserve gauge preferred base for relocation test']),
    'mpchat_ui': Lane([r'MPCHAT UI DIFFER cycle=\d+ case=\d+ phase=\d+ .* state=\d+ pixels=\d+/\d+'],
                      []),
    'alerts_ui': UiLane([r'UI DIFFER case=\d+']),
    'views_ui': UiLane([r'VIEWS UI DIFFER cycle=\d+ case=\d+']),
    'help_ui': UiLane([r'HELP UI DIFFER case=\d+ phase=\d+ controls=\d+ callbacks=\d+ pixels=\d+/\d+',
                       r'HELP UI DIFFER case=\d+ descriptor/callback/lifetime state',
                       r'HELP UI DIFFER unload font destruction \d+/\d+'], witness=''),
    'sim_ui': UiLane([r'SIM UI DIFFER case=\d+ phase=\S+ controls=\d+ callbacks=\d+ pixels=\d+/\d+',
                      r'SIM UI DIFFER case=\d+ descriptor/buffers'], witness=''),
    'world_ui': UiLane([r'WORLD UI DIFFER cycle=\d+ case=\d+ step=\d+ state=\d+ controls=\d+ callbacks=\d+ pixels=\S+'],
                       init_prefix='WORLD INIT', witness=''),
    # WORLD guarded lanes
    'world_core': Lane([_WORLD_CORE]), 'world_life': Lane([_WORLD_LIFE]),
    'world_init': Lane([r'WORLD INIT DIFFER scenario=\d+ throw=\d+ live=\d+/\d+']),
    'world_search_init': Lane([r'SEARCH INIT DIFFER scenario=\d+ throw=\d+']),
    'world_booster_init': Lane([r'BOOSTER INIT DIFFER scenario=\d+ throw=\d+ string\.live=\d+/\d+ font\.live=\d+/\d+ '
                                r'registered=\d+/\d+']),
    'world_weather_init': Lane([r'INIT DIFFER case=\d+ throw=\d+ state=\d+ font=\d+']),
    'world_wareas_init': Lane([r'INIT DIFFER scenario=\d+ throw=\d+ state=\d+ notify=\d+ font=\d+']),
    'world_time_core': Lane([r'TIME DIFFER case=\d+ op=\d+ throw=\d+']),
    'world_airport': Lane([_prefixed('AIRPORT')]), 'world_facilities': Lane([_prefixed('FACILITIES')]),
    'world_cache': Lane([_prefixed('CACHE')]), 'world_files': Lane([_prefixed('FILES')]),
    'world_list': Lane([_prefixed('LIST')]), 'world_position': Lane([_prefixed('POSITION')]),
    'world_priority': Lane([_prefixed('PRIORITY')]),
}
NATIVE_PREFIXES = ('ADVANCED', 'AIRPORT', 'BOOSTER', 'CACHE', 'COMPLEXITY', 'COPY', 'DYNAMIC', 'FACILITIES', 'FILES', 'LIST',
                   'POSITION', 'PRIORITY', 'SEARCH', 'TIME', 'WAREAS', 'WEATHER')
for _p in NATIVE_PREFIXES:
    STATIC['world_native.' + _p.lower()] = NativeLane(_p)


def lane(site, **params):
    """The decision for `site` (see STATIC) or a parameterised one: main(suite=), multip(label=), hg2d(suite=),
    gauge(gauge=), mdl(reason=), mdl_crash(model=), mpdialog(marker=), panels(flavour=, unit=, n=), render()."""
    if site in STATIC:
        return STATIC[site]
    if site == 'main':
        return summary('maindiff %s' % params['suite'])
    if site == 'multip':
        label = re.escape(params['label'])
        return Lane([r'MULTIP %s: 1200 scenarios, (?P<n>\d+) differ' % label],
                    [r'MULTIP %s: 1200 scenarios, 0 differ' % label])
    if site == 'hg2d':
        return hg2d(params['suite'])
    if site == 'gauge':
        return GaugeLane(params['gauge'])
    if site == 'mdl':
        return Lane([r'\S+ vector \d+: %s \+0x%s' % (re.escape(params['reason']), HEX)])
    if site == 'mdl_crash':
        # `attach writes` and the canary labels are checked on either side by the same exit-1 emitter: uncredited (5d)
        reasons = '|'.join(('crash state', 'crash data', 'crash GLOBAL', 'crash calls', 'event count', 'crash registers',
                            'initial crash data'))
        return Lane([r'.*%s.* vector \d+: (?:%s) \+0x%s' % (re.escape(params['model']), reasons, HEX)],
                    [r'%s\.MDL: decompiled, \d+ scenarios, 0 differences \(relocate\)' % re.escape(params['model'])])
    if site == 'mpdialog':
        return MpdialogLane(params['marker'])
    if site == 'panels':
        return PanelsLane(params['flavour'], params.get('unit'), params['n'])
    if site == 'sim1':
        return Sim1Lane(params.get('slot'), params.get('reasons'))
    if site == 'render':
        return RenderLane(params['end'])
    raise KeyError(site)


def verdict_word(site, rc, out='', err='', declared_equivalent=False, **params):
    return lane(site, **params).word(rc, out, err, declared_equivalent)


class MpdialogLane(Lane):
    """MP_DIALOG harness: the requested witness record, the controlled module unload, and no UI fault."""
    def __init__(self, marker):
        marker = marker.strip()
        super().__init__([re.escape(marker) + r'(?: [\w.]+=.*)?'],
                         require=[r'MP_DIALOG .*modules deinitialized and unloaded.*'])
        self.marker = marker

    def caught(self, rc, out='', err='', unload=True):
        lines = _lines(out, err)
        if unload:
            return super().caught(rc, out, err)
        return rc == 1 and not self._vetoed(lines) and self._record(lines)

    def baseline(self, rc, out='', err=''):
        lines = _lines(out, err)
        return rc == 0 and not self._vetoed(lines) and any(re.fullmatch(r'.*modules deinitialized and unloaded.*', l) for l in lines)


class PanelsLane(Lane):
    """PANELS: `N scenarios, D differ[: seeds]` plus its lane line (module), or the routine's `N cases, D differ (first:
    seed S)`, its lane line and `1 routines differ` (unit)."""
    def __init__(self, flavour, unit, n):
        if flavour == 'unit':
            u = re.escape(unit)
            super().__init__([r'%s +%d cases, (?P<n>[1-9]\d*) differ(?: \(first: seed \d+\))?' % (u, n)],
                             require=[r'lane %s: selected %d, executed %d, compared %d, skipped 0' % (u, n, n, n),
                                      r'1 routines differ'])
        else:
            super().__init__([r'%d scenarios, (?P<n>[1-9]\d*) differ(?:: .*)?' % n],
                             require=[r'lane module: selected %d, executed %d, compared %d, skipped 0' % (n, n, n)])


X87_REASONS = ('x87 control', 'x87 status', 'x87 tags', 'x87 live value')    # sim1diff.c's FP comparator


class Sim1Lane(Lane):
    """sim1diff `SIM1 vector=N slot=SS fp-mode=M side=1 seed=...: <reason> +off`; `slot` and `reasons` (a string or a
    tuple) restrict it for SIM1; AIR and state take any reason but `unexpected exception` and refuse `PASS:`."""
    def __init__(self, slot=None, reasons=None):
        slot_re = re.escape(slot.split('=')[-1]) if slot else r'[0-9a-f]{2,}'
        if reasons is None:
            reason_re = r'(?!unexpected exception )[^:]+?'
        else:
            reasons = reasons if isinstance(reasons, tuple) else (reasons,)
            names = [n for r in reasons for n in (X87_REASONS if r == 'x87' else (r,))]
            reason_re = '|'.join(re.escape(n) for n in names)
        super().__init__([r'SIM1 vector=\d+ slot=%s fp-mode=\d+ side=1 seed=%s: (?:%s) \+%s' % (slot_re, HEX, reason_re, HEX)],
                         vetoes=[r'PASS:.*'])


class RenderLane(Lane):
    """The rendered-frame comparison: retail repeat identical, retail against ours differs, and every game's clean end."""
    def __init__(self, end):
        super().__init__([r'retail against ours:\s+line .*'],
                         require=[r'retail against retail: identical.*'] +
                                 [r'%s: exit 0, .*end %s.*' % (side, end) for side in ('retail-a', 'retail-b', 'ours')])


# --- MP_DIALOG ---------------------------------------------------------------------------------------------------------
UNLOAD = re.compile(r'MP_DIALOG .*modules deinitialized and unloaded.*')


def _mpdialog_ok(lines, rc, expected_exit=1):
    return rc == expected_exit and not fatal(*lines)


def mpdialog_group(rc, out, group, flow_case=None, unload=False):
    """A `groups ... <group>=1` record: the 0x110a/0x110c one-liners, or `MP_DIALOG UI DIFFER cycle= case=` and the
    ` groups` line after it.  `flow_case` pins the 0x110a flow case; `unload` demands the controlled module unload."""
    lines = _lines(out)
    if not _mpdialog_ok(lines, rc) or (unload and not any(UNLOAD.fullmatch(l) for l in lines)):
        return False
    g = r'(?:\S+=\d+ )*%s=1(?: \S+=\d+)*' % re.escape(group)
    if flow_case is not None:
        one = re.compile(r'MP_DIALOG 0x110a DIFFER cycle=0 case=%d groups %s' % (flow_case, g))
        return any(one.fullmatch(l) for l in lines)
    one = re.compile(r'MP_DIALOG (?:0x110a|0x110c) DIFFER cycle=\d+ case=\d+ groups %s' % g)
    head = re.compile(r'MP_DIALOG UI DIFFER cycle=\d+ case=\d+')
    follow = re.compile(r' groups %s' % g)
    return any(one.fullmatch(l) for l in lines) or any(
        head.fullmatch(l) and follow.fullmatch(lines[i + 1]) for i, l in enumerate(lines[:-1]))


def mpdialog_render(rc, out):
    lines = _lines(out)
    return (_mpdialog_ok(lines, rc) and any(UNLOAD.fullmatch(l) for l in lines) and
            any(re.fullmatch(r'MP_DIALOG RENDER DIFFER cycle=\d+ (?:page|factory)=\S+ retail=\S+ hash=%s painted=\d+ '
                             r'replacement=\S+ hash=%s painted=\d+' % (HEX, HEX), l) for l in lines) and
            any(l == 'MP_DIALOG RENDER MUTATION DIFFER cycle=0 groups rendering=1' for l in lines))


def mpdialog_help(rc, out):
    lines = _lines(out)
    return (_mpdialog_ok(lines, rc) and any(UNLOAD.fullmatch(l) for l in lines) and
            any(re.fullmatch(r'MP_DIALOG HELP DIFFER page=\d+ case=\d+ retail calls=\d+ .*', l) for l in lines))


def mpdialog_clean(rc, out, complete):
    """A clean comparison: exit 0, the whole-line `complete` record, the module unload, no fatal diagnostic."""
    lines = _lines(out)
    return (_mpdialog_ok(lines, rc, 0) and any(UNLOAD.fullmatch(l) for l in lines) and
            (complete is None or any(re.fullmatch(complete, l) for l in lines)))


# --- runner-level status -----------------------------------------------------------------------------------------------
def built(returncode, artifact_exists):
    """A mutant is built only by a successful build that leaves the artifact: a failed build can leave a stale one."""
    return returncode == 0 and bool(artifact_exists)


def runner_exit(caught, total):
    """The process status of a runner that completed its suite: any miss fails it."""
    return 0 if caught == total else 1
