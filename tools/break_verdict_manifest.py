"""The fixture manifest of check_break_verdicts.py (Cleanup 5a): the audited verdict sites, and for every distinct lane the
transcripts its live verdict must classify.  Data only; import-safe.

ENTRIES   one row per audited Python runner: the file that makes the decision, the lanes it calls and what the import
          gate must find there.
LANES     one row per distinct lane (site + params): a genuine positive, the zero-count and clean forms, a wrong-lane
          record.  check_break_verdicts.py expands each row into the statuses (1, 0, 2, 124, -11) and the fatal, guard and
          fixture variants in either stream.
SPECIAL   hand-written cases from the spec's acceptance list: (name, site, params, call kwargs, rc, stdout, stderr,
          declared_equivalent, expected classification).
Classification is one of caught / equivalent / missed (clean run, nothing found) / crashed (anything else).
The runner exit status of a case is 0 for caught and equivalent, 1 otherwise (break_verdict.runner_exit).
"""
import sys
sys.dont_write_bytecode = True

# --- the audited verdict sites -------------------------------------------------------------------------------------------
# (audit row, file, [(site, params)], extra) ; a site named 'fn:<name>' is a break_verdict function the file must call;
# extra['delegate'] names the file that holds the call when the audited file imports it.
E = []


def entry(row, file, sites, **extra):
    E.append((row, file, sites, extra))


entry('ALERTS events', 'alerts_breaks.py', [('alerts_events', {})])
entry('ALERTS objects', 'alerts_object_breaks.py', [('alerts_objects', {})])
entry('ALERTS UI', 'alerts_ui_breaks.py', [('alerts_ui', {})])
entry('FLIGHTS', 'flights_breaks.py', [('flights', {})])
entry('Gauge collection', 'gauge_breaks.py', [('gauge', {'gauge': 'learchrn'})])
entry('Warning/suction', 'gauges_breaks.py', [('gauges', {})])
entry('HELP events', 'help_breaks.py', [('help_events', {})])
entry('HELP UI', 'help_ui_breaks.py', [('help_ui', {})])
entry('HG2D', 'hg2d_breaks.py', [('hg2d', {'suite': 'polygons'})])
entry('HOST runtime', 'host_rt_breaks.py', [('host_rt', {})])
entry('MAIN', 'main_breaks.py', [('main', {'suite': 'records'})])
entry('MDL normal', 'mdl_breaks.py', [('mdl', {'reason': '.data'})])
entry('MDL normal module', 'mdl_module_breaks.py', [('mdl', {'reason': 'relocated pointer'})])
entry('MDL crash', 'mdl_crash_breaks.py', [('mdl_crash', {'model': 'CESSNA182S_C'})])
entry('MDL normal render', 'mdl_render_break.py', [('render', {'end': '00000258'})])
entry('MDL crash render', 'mdl_crash_render_break.py', [('render', {'end': '000004b0'})])
entry('MPCHAT UI', 'mpchat_ui_breaks.py', [('mpchat_ui', {})])
entry('MPDIALOG common', 'mpdialog_common_breaks.py', [('mpdialog', {'marker': 'MP_DIALOG COMMON DIFFER'})],
      delegate='mpdialog_review_breaks.py')
entry('MPDIALOG construction', 'mpdialog_construction_breaks.py',
      [('mpdialog', {'marker': 'MP_DIALOG CONSTRUCTION DIFFER page=5'})])
entry('MPDIALOG create failure', 'mpdialog_create_failure_breaks.py',
      [('mpdialog', {'marker': 'MP_DIALOG CREATE FAILURE DIFFER page=0 '})], delegate='mpdialog_review_breaks.py')
entry('MPDIALOG exception', 'mpdialog_exception_breaks.py',
      [('mpdialog', {'marker': 'MP_DIALOG MODULE INIT DIFFER case=3 '})], delegate='mpdialog_review_breaks.py')
entry('MPDIALOG retained', 'mpdialog_retained_breaks.py',
      [('mpdialog', {'marker': 'MP_DIALOG CONSTRUCTION DIFFER page=0 '})], delegate='mpdialog_review_breaks.py')
entry('MPDIALOG review', 'mpdialog_review_breaks.py', [('mpdialog', {'marker': 'MP_DIALOG BOUNDARY DIFFER page=1'})])
entry('MPDIALOG UI', 'mpdialog_ui_breaks.py', [('fn:mpdialog_group', {}), ('fn:mpdialog_render', {}), ('fn:mpdialog_help', {})])
entry('MULTIP', 'multip_breaks.py', [('multip', {'label': 'send-one/drain/flush'})])
entry('OPTIONS', 'options_breaks.py', [('options', {})])
entry('FE CHAIN', 'fe_chain_breaks.py', [('fn:runner_exit', {}), ('fe', {}), ('fegrid', {}), ('chain', {})])
entry('Module registers', 'module_regs_breaks.py', [('fn:runner_exit', {}), ('chain', {}), ('analysis', {}), ('reality', {}), ('slew', {}), ('winmsg', {}), ('demo', {}), ('booster', {}), ('regs', {})])
entry('Library registers', 'library_regs_breaks.py', [('fn:runner_exit', {}), ('regs', {})])
entry('Register cover', 'regs_breaks.py', [('fn:runner_exit', {}), ('regs', {})])
entry('FTOL', 'ftol_breaks.py', [('ftol', {}), ('fn:runner_exit', {})])
entry('MFC', 'mfc_breaks.py', [('mfc', {}), ('fn:runner_exit', {})])
entry('SIM1', 'sim1_breaks.py', [('sim1', {'slot': 'slot=18', 'reasons': 'output/guards'})])
entry('SIM1 AIR', 'sim1_air_breaks.py', [('sim1', {})])
entry('SIM1 state', 'sim1_state_breaks.py', [('sim1', {})])
entry('SIM1R', 'sim1r_breaks.py', [('sim1r', {}), ('fn:runner_exit', {})])
entry('SIM events', 'sim_breaks.py', [('sim_events', {})])
entry('SIM UI', 'sim_ui_breaks.py', [('sim_ui', {})])
entry('SIMSUI', 'simsui_breaks.py', [('simsui', {})])
entry('VIEWS events', 'views_breaks.py', [('views_events', {})])
entry('VIEWS UI', 'views_ui_breaks.py', [('views_ui', {})])
for label, file, lane in (('WORLD advanced core', 'world_advanced_core_breaks.py', 'world_time_core'),
                          ('WORLD advanced life', 'world_advanced_life_breaks.py', 'world_life'),
                          ('WORLD airport', 'world_airport_breaks.py', 'world_airport'),
                          ('WORLD airport life', 'world_airport_life_breaks.py', 'world_life'),
                          ('WORLD booster', 'world_booster_breaks.py', 'world_core'),
                          ('WORLD booster life', 'world_booster_life_breaks.py', 'world_life'),
                          ('WORLD core', 'world_breaks.py', 'world_core'),
                          ('WORLD cache', 'world_cache_breaks.py', 'world_cache'),
                          ('WORLD cache life', 'world_cache_life_breaks.py', 'world_life'),
                          ('WORLD complexity', 'world_complexity_breaks.py', 'world_core'),
                          ('WORLD complexity init', 'world_complexity_init_breaks.py', 'world_core'),
                          ('WORLD complexity life', 'world_complexity_life_breaks.py', 'world_life'),
                          ('WORLD copy', 'world_copy_breaks.py', 'world_core'),
                          ('WORLD copy life', 'world_copy_life_breaks.py', 'world_life'),
                          ('WORLD dynamic', 'world_dynamic_breaks.py', 'world_core'),
                          ('WORLD dynamic init', 'world_dynamic_init_breaks.py', 'world_core'),
                          ('WORLD dynamic life', 'world_dynamic_life_breaks.py', 'world_life'),
                          ('WORLD facilities', 'world_facilities_breaks.py', 'world_facilities'),
                          ('WORLD facilities life', 'world_facilities_life_breaks.py', 'world_life'),
                          ('WORLD files', 'world_files_breaks.py', 'world_files'),
                          ('WORLD files life', 'world_files_life_breaks.py', 'world_life'),
                          ('WORLD init', 'world_init_breaks.py', 'world_init'),
                          ('WORLD life', 'world_life_breaks.py', 'world_life'),
                          ('WORLD list', 'world_list_breaks.py', 'world_list'),
                          ('WORLD list life', 'world_list_life_breaks.py', 'world_life'),
                          ('WORLD position', 'world_position_breaks.py', 'world_position'),
                          ('WORLD position life', 'world_position_life_breaks.py', 'world_life'),
                          ('WORLD search', 'world_search_breaks.py', 'world_core'),
                          ('WORLD search init', 'world_search_init_breaks.py', 'world_search_init'),
                          ('WORLD search life', 'world_search_life_breaks.py', 'world_life'),
                          ('WORLD UI', 'world_ui_breaks.py', 'world_ui')):
    entry(label, file, [(lane, {})])
entry('WORLD time', 'world_time_breaks.py', [('world_time_core', {}), ('world_life', {})])
entry('WORLD weather', 'world_weather_breaks.py', [('world_weather_init', {}), ('world_life', {}), ('world_core', {})])
entry('WORLD wareas', 'world_wareas_breaks.py',
      [('world_native.wareas', {}), ('world_wareas_init', {}), ('world_life', {}), ('world_core', {})])
entry('WORLD priority', 'world_priority_breaks.py', [('world_native.priority', {}), ('world_life', {}), ('world_priority', {})])
entry('WORLD booster native', 'world_booster_native_breaks.py', [('world_native.booster', {}), ('world_booster_init', {})])
entry('WORLD advanced native', 'world_advanced_native_breaks.py', [('world_native.advanced', {})])
# the twelve runners that call world_native.ui_main: the marker they pass names the lane
for prefix, file in (('AIRPORT', 'world_airport_native_breaks.py'), ('CACHE', 'world_cache_native_breaks.py'),
                     ('COMPLEXITY', 'world_complexity_native_breaks.py'), ('COPY', 'world_copy_native_breaks.py'),
                     ('DYNAMIC', 'world_dynamic_native_breaks.py'), ('FACILITIES', 'world_facilities_native_breaks.py'),
                     ('FILES', 'world_files_native_breaks.py'), ('LIST', 'world_list_native_breaks.py'),
                     ('POSITION', 'world_position_native_breaks.py'), ('SEARCH', 'world_search_native_breaks.py'),
                     ('TIME', 'world_time_native_breaks.py'), ('WEATHER', 'world_weather_native_breaks.py')):
    entry('WORLD %s native' % prefix.lower(), file, [('world_native.' + prefix.lower(), {})], marker=prefix + ' UI DIFFER',
          delegate='world_native.py')
entry('WORLD native shared', 'world_native.py', [('fn:lane', {})])
for label, file, lane in (('WINDOW', 'window_breaks.py', 'window'), ('WINMSG', 'winmsg_breaks.py', 'winmsg'),
                          ('REALITY', 'reality_breaks.py', 'reality'), ('ANALYSIS', 'analysis_breaks.py', 'analysis'),
                          ('MPCHAT', 'mpchat_breaks.py', 'mpchat'), ('HOST', 'host_breaks.py', 'host'),
                          ('CONTROLS', 'controls_breaks.py', 'controls')):
    entry(label, file, [(lane, {})])
entry('CONTROLS build gate', 'controls_breaks.py', [('fn:built', {})])
entry('G3D', 'g3d_breaks.py', [('fn:fatal', {})])
entry('PANELS', 'panels_breaks.py', [('panels', {'flavour': 'module', 'n': 400})])

# --- the lanes ----------------------------------------------------------------------------------------------------------
HOST_FAULT = 'FAULT scenario=3 op=1 (op_fixed_step, 0xa460) side=1 code=c0000005 address=0x401000'
L = []


def lane(site, pos, stream='err', zero=None, clean=None, wrong=None, **params):
    """pos/zero/clean/wrong are (stream, text); zero/clean/wrong may be None."""
    L.append(dict(site=site, params=params, pos=(stream, pos), zero=zero, clean=clean, wrong=wrong))


EVENTS_OP = 'DIFFER scenario=7 op=3 (op_name) throw=0 seed=5f1a6c2d script=2 returns=1/2'
RVA_OP = 'DIFFER scenario=7 op=3 (op_fixed_step, 0xa460) seed=51e1'
WRONG = ('err', 'DIFFER scenario=7 op=3')       # an incomplete record of any lane
lane('alerts_events', 'DIFFER scenario=7 seed=0badf00d entry=3\nRETAIL:\nx\nOURS:\ny', wrong=('err', 'DIFFER scenario=7 seed=0badf00d operation=3'))
lane('alerts_objects', 'DIFFER scenario=7 seed=0badf00d operation=3\nRETAIL:\nx\nOURS:\ny', wrong=('err', 'DIFFER scenario=7 seed=0badf00d entry=3'))
for site in ('flights', 'help_events', 'options'):
    lane(site, EVENTS_OP, wrong=('err', RVA_OP))
lane('sim_events', 'DIFFER scenario=7 op=3 (op_name) kind=2 throw=0 seed=73a915e2 result=1/2', wrong=('err', EVENTS_OP))
lane('simsui', RVA_OP, wrong=('err', EVENTS_OP))
lane('views_events', 'DIFFER scenario=7 seed=7e51a23b operation=3 return=1/2\nRETAIL:\nx\nOURS:\ny', wrong=('err', EVENTS_OP))
lane('host_rt', RVA_OP + '\nbyte offset=4 retail=00 ours=01\nRETAIL:\nfault code=c0000005 access=0 address=0x0\nOURS:\nok',
     clean=('out', "HOST runtime: 2000 scenarios, 31 operations, 4000 comparisons, 0 differ; seed=1f faults=2 timeouts=1 "
                   "(retail's, not compared) max_calls=5"), wrong=('err', EVENTS_OP))
lane('sim1r', RVA_OP + '\nbyte data+4 retail=00 ours=01 initial=00\nRETAIL:\nfault code=c0000005 address=0x0\nOURS:\nok',
     clean=('out', 'SIM1: 400 scenarios, 12 operations, 800 comparisons, 0 differ; seed=51e1 snapshots=3 faults=1 timeouts=0'),
     wrong=('err', EVENTS_OP))
for site, text in (('host', 'hostdiff'), ('window', 'windowdiff'), ('winmsg', 'winmsgdiff'), ('reality', 'realitydiff'),
                   ('analysis', 'analysisdiff'), ('mpchat', 'mpchatdiff'), ('controls', 'controlsdiff'), ('g3d', 'g3ddiff'),
                   ('ftol', 'ftoldiff'), ('mfc', 'mfcdiff')):
    if site == 'host':
        lane(site, 'hostdiff: 3 differ', 'out', zero=('out', 'hostdiff: 0 differ'), clean=('out', 'hostdiff: 0 differ'),
             wrong=('out', 'windowdiff: 2000 scenarios, 3 differ'))
    else:
        lane(site, '%s: 2000 scenarios, 3 differ' % text, 'out', zero=('out', '%s: 2000 scenarios, 0 differ' % text),
             clean=('out', '%s: 2000 scenarios, 0 differ' % text), wrong=('out', 'hostdiff: 3 differ'))
for site in ('fe', 'chain'):
    lane(site, '200 scenarios, 3 differ', 'out', zero=('out', '200 scenarios, 0 differ'), clean=('out', '200 scenarios, 0 differ'),
         wrong=('out', 'windowdiff: 200 scenarios, 3 differ'))
lane('fegrid', 'FE grid: 223700 comparisons, 3 mismatches', 'out', zero=('out', 'FE grid: 223700 comparisons, 0 mismatches'),
     clean=('out', 'FE grid: 223700 comparisons, 0 mismatches'), wrong=('out', '200 scenarios, 3 differ'))
lane('regs', 'registers: 3 differ', 'out', zero=('out', 'registers: 0 differ'), clean=('out', 'registers: 0 differ'),
     wrong=('out', '200 scenarios, 3 differ'))
lane('main', 'maindiff records: 2000 scenarios, 1 differ', 'out', zero=('out', 'maindiff records: 2000 scenarios, 0 differ'),
     clean=('out', 'maindiff records: 2000 scenarios, 0 differ'), wrong=('out', 'maindiff areas: 2000 scenarios, 1 differ'),
     suite='records')
lane('multip', 'MULTIP send-one/drain/flush: 1200 scenarios, 2 differ', 'out',
     zero=('out', 'MULTIP send-one/drain/flush: 1200 scenarios, 0 differ'),
     clean=('out', 'MULTIP send-one/drain/flush: 1200 scenarios, 0 differ'),
     wrong=('out', 'MULTIP receive-one/dequeue: 1200 scenarios, 2 differ'), label='send-one/drain/flush')
lane('gauges', 'scenario 3 op 2 side 1 callback mismatch', wrong=('err', 'scenario 3 op 2 side 0 callback mismatch'))
lane('gauges', 'scenario 0 op 0 .data+0x4: 0x1 != 0x2', wrong=('err', 'initial data/bitmap comparison failed'))
lane('gauges', 'clamp mismatch: input 4000000000000000 pc 0 rc 0: 1 != 2', wrong=('err', 'initial data/bitmap comparison failed'))
lane('gauge', 'LEARCHRN fn 0x4010 case 3 mismatch: eax 1/2 fp 0000000000000000:0000/0000000000000000:0000 status 0/0 calls 1/1',
     clean=('out', 'LEARCHRN: 4 entries, 40 vectors, 12 PANELS calls, image/text/bitmaps/FP flags match'),
     wrong=('err', 'OTHER fn 0x4010 case 3 mismatch: eax 1/2 fp 0:0/0:0 status 0/0 calls 1/1'), gauge='learchrn')
lane('mpchat_ui', 'MPCHAT UI DIFFER cycle=1 case=2 phase=3 initial state=1 pixels=10/10\nfirst pixel difference byte=3 retail=0 ours=1',
     wrong=('err', 'UI DIFFER case=3'))
lane('alerts_ui', 'UI DIFFER case=3\nRETAIL:\nx\nOURS:\ny', wrong=('err', 'VIEWS UI DIFFER cycle=0 case=1'))
lane('views_ui', 'VIEWS UI DIFFER cycle=0 case=1\nRETAIL:\nx\nOURS:\ny', wrong=('err', 'UI DIFFER case=3'))
lane('help_ui', 'HELP UI DIFFER case=1 phase=2 controls=0 callbacks=1 pixels=3/3', wrong=('err', 'SIM UI DIFFER case=1 phase=ab controls=0 callbacks=1 pixels=3/3'))
lane('sim_ui', 'SIM UI DIFFER case=1 phase=ab controls=0 callbacks=1 pixels=3/3', wrong=('err', 'HELP UI DIFFER case=1 phase=2 controls=0 callbacks=1 pixels=3/3'))
lane('world_ui', 'WORLD UI DIFFER cycle=0 case=1 step=2 state=1 controls=0 callbacks=0 pixels=1/1', wrong=('err', 'AIRPORT UI DIFFER cycle=0 case=1 step=2 state=1 controls=0 callbacks=0'))
CORE = 'DIFFER scenario=7 operation=3 throw=0'
LIFE = 'DIFFER scenario=7 operation=3 throw=0 seed=4a971b63'
lane('world_core', CORE, wrong=('err', 'AIRPORT DIFFER scenario=7 operation=3 throw=0'))
lane('world_life', LIFE, wrong=('err', CORE))
lane('world_init', 'WORLD INIT DIFFER scenario=7 throw=0 live=1/2\nRETAIL:\nx\nOURS:\ny', wrong=('err', CORE))
lane('world_search_init', 'SEARCH INIT DIFFER scenario=7 throw=0\nRETAIL:\nx\nOURS:\ny', wrong=('err', CORE))
lane('world_booster_init', 'BOOSTER INIT DIFFER scenario=7 throw=0 string.live=1/1 font.live=1/1 registered=1/2\nRETAIL:\nx\nOURS:\ny', wrong=('err', CORE))
lane('world_weather_init', 'INIT DIFFER case=7 throw=0 state=1 font=0\nRETAIL:\nx\nOURS:\ny', wrong=('err', CORE))
lane('world_wareas_init', 'INIT DIFFER scenario=7 throw=0 state=1 notify=0 font=0\nRETAIL:\nx\nOURS:\ny', wrong=('err', 'INIT DIFFER case=7 throw=0 state=1 font=0'))
lane('world_time_core', 'TIME DIFFER case=7 op=3 throw=0', wrong=('err', CORE))
lane('world_airport', 'AIRPORT DIFFER scenario=7 operation=3 throw=0', wrong=('err', CORE))
lane('world_facilities', 'FACILITIES DIFFER scenario=7 operation=3 throw=0', wrong=('err', CORE))
for site, prefix in (('world_cache', 'CACHE'), ('world_files', 'FILES'), ('world_list', 'LIST'), ('world_position', 'POSITION'),
                     ('world_priority', 'PRIORITY')):
    lane(site, '%s DIFFER scenario=7 op=3 throw=0 string.live=1/2' % prefix, wrong=('err', CORE))
for reason in ('copy calls', '.data', 'state/canaries'):
    lane('mdl', 'orig/Models/CESSNA182RRG_N.MDL vector 5: %s +0x12' % reason, wrong=('err', 'orig/Models/X.MDL vector 5: extra copy +0x1'), reason=reason)
for reason in ('relocated pointer', 'initial model data/header/Linkage', 'copy count', 'state init', 'lifecycle ecx/edx', 'resource bytes'):
    lane('mdl', 'orig/Models/CESSNA182RRG_N.MDL vector 5: %s +0x12' % reason, wrong=('err', 'orig/Models/X.MDL vector 5: load +0x0'), reason=reason)
lane('mdl_crash', 'orig/Models/CESSNA182S_C.MDL vector 4: crash state +0x10',
     clean=('out', 'CESSNA182S_C.MDL: decompiled, 2000 scenarios, 0 differences (relocate)'),
     wrong=('err', 'orig/Models/CESSNA182S_C.MDL vector 4: ESP imbalance +0x1'), model='CESSNA182S_C')
lane('sim1', 'SIM1 vector=3 slot=18 fp-mode=1 side=1 seed=53494d31: output/guards +1c', 'out',
     wrong=('out', 'SIM1 vector=3 slot=18 fp-mode=1 side=0 seed=53494d31: output/guards +1c'), slot='slot=18', reasons='output/guards')
lane('sim1', 'SIM1 vector=3 slot=18 fp-mode=1 side=1 seed=53494d31: state +1c', 'out',
     wrong=('out', 'SIM1 vector=3 slot=18 fp-mode=1 side=1 seed=53494d31: unexpected exception +0'))
RENDER = ['retail-a: exit 0, 600 lines, frame end 00000258', 'retail-b: exit 0, 600 lines, frame end 00000258',
          'ours: exit 0, 600 lines, frame end 00000258', 'retail against retail: identical',
          'retail against ours:   line 12: x != y']
lane('render', '\n'.join(RENDER), 'out', wrong=('out', '\n'.join(RENDER[:4])), end='00000258')
lane('panels', '400 scenarios, 3 differ: 7 12 19\nlane module: selected 400, executed 400, compared 400, skipped 0', 'out',
     wrong=('out', '400 scenarios, 3 differ: 7 12 19'), flavour='module', n=400)
lane('panels', 'ROUTINE_NAME 400 cases, 1 differ (first: seed 7)\nlane ROUTINE_NAME: selected 400, executed 400, compared 400, skipped 0\n1 routines differ',
     'out', wrong=('out', 'ROUTINE_NAME 400 cases, 1 differ (first: seed 7)'), flavour='unit', unit='ROUTINE_NAME', n=400)
HG = {'polygons': 'polygons scenario 7 step 3 differs: eax 00000000/00000001 events 00000002/00000002',
      'drawing': 'drawing scenario 7 step 3 slot 44 differs: register 1 00000000/00000001',
      'device_upload': 'device_upload differs: scenario 7 operation 3 surface 0 pixel +c, 00 != 01'}
lane('hg2d', HG['polygons'], 'out', wrong=('out', 'fills scenario 7 step 3 differs: eax 00000000/00000001 events 00000002/00000002'), suite='polygons')
lane('hg2d', HG['drawing'], 'out', wrong=('out', 'polygons scenario 7 step 3 slot 44 differs: register 1 0/1'), suite='drawing')
lane('hg2d', HG['device_upload'], 'out', wrong=('out', 'device_upload differs: scenario 7 operation 3'), suite='device_upload')
lane('hg2d', 'projective_plane scenario 7 step 3 differs: mip heap', 'out', wrong=('out', 'projective scenario 7 step 3 differs: mip heap'), suite='projective_plane')
for prefix in ('ADVANCED', 'AIRPORT', 'BOOSTER', 'CACHE', 'COMPLEXITY', 'COPY', 'DYNAMIC', 'FACILITIES', 'FILES', 'LIST', 'POSITION',
               'PRIORITY', 'SEARCH', 'TIME', 'WAREAS', 'WEATHER'):
    lane('world_native.' + prefix.lower(),
         '%s UI DIFFER cycle=1 case=2 step=3 state=1 controls=0 %s=0%s\nRETAIL:\nx\nOURS:\ny' % (
             prefix, 'logs' if prefix == 'WAREAS' else 'callbacks', ' pixels=0' if prefix in ('WAREAS', 'ADVANCED', 'AIRPORT') else ''),
         wrong=('err', '%s UI DIFFER ownership' % prefix))
lane('mpdialog', 'MP_DIALOG COMMON DIFFER page=2 case=1\nMP_DIALOG construction comparison: 1 differing classes; modules deinitialized and unloaded',
     'out', wrong=('out', 'MP_DIALOG COMMON DIFFER page=2 case=1'), marker='MP_DIALOG COMMON DIFFER')
lane('mpdialog', 'MP_DIALOG CONSTRUCTION DIFFER page=5 retail_count=1 replacement_count=2\nMP_DIALOG construction comparison: 1 differing classes; modules deinitialized and unloaded',
     'out', wrong=('out', 'MP_DIALOG CONSTRUCTION DIFFER page=50 retail_count=1 replacement_count=2\nMP_DIALOG x; modules deinitialized and unloaded'),
     marker='MP_DIALOG CONSTRUCTION DIFFER page=5')
lane('mpdialog', 'MP_DIALOG MODULE INIT DIFFER case=3 retail=ok replacement=bad value\nMP_DIALOG module init comparison: 1 differing cases; modules deinitialized and unloaded',
     'out', wrong=('out', 'MP_DIALOG MODULE INIT DIFFER case=2 retail=ok replacement=bad\nMP_DIALOG x; modules deinitialized and unloaded'),
     marker='MP_DIALOG MODULE INIT DIFFER case=3 ')
lane('mpdialog', 'MP_DIALOG DETAILS ERROR MATRIX DIFFER\nMP_DIALOG help comparison: 1 differing cases; modules deinitialized and unloaded',
     'out', wrong=('out', 'MP_DIALOG DETAILS UPDATE MATRIX DIFFER\nMP_DIALOG help comparison: 1 differing cases; modules deinitialized and unloaded'),
     marker='MP_DIALOG DETAILS ERROR MATRIX DIFFER')

# AIR and state harnesses print wider slots (sim1diff's %02x), and the FP comparator's four x87 labels
for slot in ('ae90', '10c40', '110a0'):
    lane('sim1', 'SIM1 vector=3 slot=%s fp-mode=1 side=1 seed=53494d31: complete seeded state +1c' % slot, 'out',
         wrong=('out', 'SIM1 vector=3 slot=%s fp-mode=1 side=0 seed=53494d31: complete seeded state +1c' % slot))
lane('render', '\n'.join(r.replace('00000258', '000004b0') for r in RENDER), 'out',
     wrong=('out', '\n'.join(r for r in RENDER)), end='000004b0')      # crash render: 1200 passes

# --- hand-written cases --------------------------------------------------------------------------------------------------
S = []


def special(name, site, params, rc, out='', err='', expect='caught', equiv=False, **call):
    S.append(dict(name=name, site=site, params=params, rc=rc, out=out, err=err, expect=expect, equiv=equiv, call=call))


# HOST: a timeout is never a catch, whatever the harness had printed
special('HOST exit 124 with 3 differ', 'host', {}, 124, out='hostdiff: 3 differ\nhostdiff: hung (timeout)', expect='crashed')
special('HOST exit 124 alone', 'host', {}, 124, out='hostdiff: hung (timeout)', expect='crashed')
special('HOST fs-same later clean exit 0', 'host', {}, 0, out='hostdiff: 0 differ', expect='equivalent', equiv=True)
special('HOST clean exit 0 without a record', 'host', {}, 0, out='', expect='crashed', equiv=True)
special('HOST clean exit 0 after a fatal message box', 'host', {}, 0, out='hostdiff: a fatal message box: x\nhostdiff: 0 differ', expect='crashed', equiv=True)
# HOST runtime and SIM1R: a standalone watchdog in OURS: voids a valid catch
for site, rec in (('host_rt', RVA_OP), ('sim1r', RVA_OP)):
    base = rec + '\nbyte offset=4 retail=00 ours=01\nRETAIL:\nok\nOURS:\n'
    special('%s valid mismatch' % site, site, {}, 1, err=base + 'ok\n', expect='caught')
    special('%s standalone timeout in OURS' % site, site, {}, 1, err=base + 'timeout\n', expect='crashed')
    special('%s compared fault is not fatal' % site, site, {}, 1, err=base + 'fault code=c0000005 address=0x0\n', expect='caught')
    special('%s fatal FAULT beside a mismatch' % site, site, {}, 1, err=HOST_FAULT + '\n' + base, expect='crashed')
    special('%s clean summary counters are not a watchdog' % site, site, {}, 0,
            out=("HOST runtime: 2000 scenarios, 31 operations, 4000 comparisons, 0 differ; seed=1f faults=2 timeouts=1 (retail's, not compared) max_calls=5"
                 if site == 'host_rt' else 'SIM1: 400 scenarios, 12 operations, 800 comparisons, 0 differ; seed=51e1 snapshots=3 faults=1 timeouts=1'),
            expect='missed')
# PANELS: a unit timeout leaves the module lane its own catch; the lanes are independent
special('PANELS module fallback after unit timeout', 'panels', {'flavour': 'module', 'n': 400}, 1,
        out='400 scenarios, 3 differ: 7 12 19\nlane module: selected 400, executed 400, compared 400, skipped 0', expect='caught')
special('PANELS module without its lane line', 'panels', {'flavour': 'module', 'n': 400}, 1,
        out='400 scenarios, 3 differ: 7 12 19', expect='crashed')
special('PANELS module count other than 400', 'panels', {'flavour': 'module', 'n': 400}, 1,
        out='399 scenarios, 3 differ: 7 12 19\nlane module: selected 399, executed 399, compared 399, skipped 0', expect='crashed')
special('PANELS unit with first seed, lane and 1 routines differ', 'panels', {'flavour': 'unit', 'unit': 'ROUTINE_NAME', 'n': 400}, 1,
        out='ROUTINE_NAME        400 cases, 1 differ (first: seed 7)\nlane ROUTINE_NAME: selected 400, executed 400, compared 400, skipped 0\n1 routines differ',
        expect='caught')
special('PANELS unit lane skipped', 'panels', {'flavour': 'unit', 'unit': 'ROUTINE_NAME', 'n': 400}, 1,
        out='ROUTINE_NAME        400 cases, 1 differ (first: seed 7)\nlane ROUTINE_NAME: selected 400, executed 399, compared 399, skipped 1\n1 routines differ',
        expect='crashed')
special('PANELS unit hang (exit 4)', 'panels', {'flavour': 'unit', 'unit': 'ROUTINE_NAME', 'n': 400}, 4,
        out='ROUTINE_NAME        400 cases, 1 differ (first: seed 7)\nHANG', expect='crashed')
# HG2D
special('HG2D scalar form in its suite', 'hg2d', {'suite': 'fills'}, 1, out='fills scenario 7 step 3 differs: eax 00000001 expected 00000002', expect='caught')
special('HG2D mip heap in its suite', 'hg2d', {'suite': 'projective_mip_build'}, 1, out='projective_mip_build scenario 7 step 3 differs: mip heap', expect='caught')
special('HG2D software vector name binds to its parent suite', 'hg2d', {'suite': 'perspective_fill'}, 1,
        out='shaded-fallback-rotation-and-scratch scenario 0 step 2 differs: call count 00000001 expected 00000003', expect='caught')
special('HG2D software vector name under another suite', 'hg2d', {'suite': 'polygons'}, 1,
        out='shaded-fallback-rotation-and-scratch scenario 0 step 2 differs: call count 00000001 expected 00000003', expect='crashed')
special('HG2D colour fixtures under colours', 'hg2d', {'suite': 'colours'}, 1, out='colour fixtures scenario 1 step 0 differs: mode 00000001 expected 00000002', expect='caught')
special('HG2D palette layout under colours', 'hg2d', {'suite': 'colours'}, 1, out='palette layout scenario 1 step 0 differs: x 00000001 expected 00000002', expect='caught')
special('HG2D colours under polygons', 'hg2d', {'suite': 'polygons'}, 1, out='colours scenario 1 step 0 differs: x 00000001 expected 00000002', expect='crashed')
special('HG2D disc vertex trace is not a completion', 'hg2d', {'suite': 'device_disc'}, 1, out='disc vertex 3 field 1 differs: 00000001/00000002', expect='crashed')
special('HG2D disc x87 trace is not a completion', 'hg2d', {'suite': 'device_disc'}, 1, out='disc x87 status differs: 1/2', expect='crashed')
special('HG2D fixture failed beside a scalar mismatch', 'hg2d', {'suite': 'fills'}, 1,
        out='fixture failed: fills scenario 1 step 2, x 1 expected 2\nfills scenario 7 step 3 differs: eax 00000001 expected 00000002', expect='crashed')
special('HG2D fixture failed in stderr beside a positive', 'hg2d', {'suite': 'polygons'}, 1, out=HG['polygons'],
        err='fixture failed at hg2ddiff.c:99, scenario 1 side 0 step 0', expect='crashed')
special('HG2D incidental differs text', 'hg2d', {'suite': 'polygons'}, 1, out='the text of this test differs: slightly', expect='crashed')
# MAIN: the record names the invoked suite, for a catch and for equivalence
special('MAIN areas rejects a records mismatch', 'main', {'suite': 'areas'}, 1, out='maindiff records: 2000 scenarios, 1 differ', expect='crashed')
special('MAIN areas rejects a records clean record', 'main', {'suite': 'areas'}, 0, out='maindiff records: 2000 scenarios, 0 differ', expect='crashed', equiv=True)
special('MAIN areas catches its own', 'main', {'suite': 'areas'}, 1, out='maindiff areas: 2000 scenarios, 1 differ', expect='caught')
special('MAIN areas equivalence on its own clean record', 'main', {'suite': 'areas'}, 0, out='maindiff areas: 2000 scenarios, 0 differ', expect='equivalent', equiv=True)
special('MAIN natives', 'main', {'suite': 'natives'}, 1, out='maindiff natives: 2000 scenarios, 2 differ', expect='caught')
# WORLD native: each paired record catches alone, ownership vetoes, retail-side records veto
WEATHER = 'WEATHER UI DIFFER cycle=1 case=2 step=3 state=1 controls=0 callbacks=0'
WAREAS = 'WAREAS UI DIFFER cycle=1 case=2 step=3 state=1 controls=0 logs=0 pixels=0'
special('WEATHER paired record alone', 'world_native.weather', {}, 1, err=WEATHER, expect='caught')
special('WAREAS paired record alone', 'world_native.wareas', {}, 1, err=WAREAS, expect='caught')
special('WEATHER paired plus ownership', 'world_native.weather', {}, 1, err=WEATHER + '\nWEATHER UI DIFFER ownership', expect='crashed')
special('WAREAS paired plus the shared ownership label', 'world_native.wareas', {}, 1, err=WAREAS + '\nWEATHER UI DIFFER ownership', expect='crashed')
special('WEATHER ownership alone', 'world_native.weather', {}, 1, err='WEATHER UI DIFFER ownership', expect='crashed')
special('WAREAS ownership alone (shared label)', 'world_native.wareas', {}, 1, err='WEATHER UI DIFFER ownership', expect='crashed')
special('WAREAS notify deletion, exit 1', 'world_native.wareas', {}, 1, err='WAREAS UI DIFFER notify deletion', expect='caught')
special('WAREAS notify deletion, exit 2 (retail)', 'world_native.wareas', {}, 2, err='WAREAS UI DIFFER notify deletion', expect='crashed')
special('WAREAS scalar deletion uncredited', 'world_native.wareas', {}, 1, err='WAREAS UI DIFFER scalar deletion', expect='crashed')
special('WAREAS font cleanup uncredited', 'world_native.wareas', {}, 1, err='WAREAS UI DIFFER font cleanup', expect='crashed')
special('WAREAS close witness side=1', 'world_native.wareas', {}, 1, err='WAREAS UI DIFFER close witness side=1 step=3', expect='caught')
special('WAREAS close witness side=0', 'world_native.wareas', {}, 1, err='WAREAS UI DIFFER close witness side=0 step=3', expect='crashed')
special('WEATHER font cleanup side=1', 'world_native.weather', {}, 1, err='WEATHER UI DIFFER font cleanup side=1 destroys=0', expect='caught')
special('WEATHER font cleanup side=0 (retail)', 'world_native.weather', {}, 1, err='WEATHER UI DIFFER font cleanup side=0 destroys=0', expect='crashed')
special('WEATHER collect, exit 1 names ours', 'world_native.weather', {}, 1, err='WEATHER UI DIFFER collect', expect='caught')
special('WEATHER collect, exit 2 is retail', 'world_native.weather', {}, 2, err='WEATHER UI DIFFER collect', expect='crashed')
special('WEATHER module lifetime uncredited', 'world_native.weather', {}, 1, err='WEATHER UI DIFFER module lifetime', expect='crashed')
special('WEATHER dialog deletion uncredited', 'world_native.weather', {}, 1, err='WEATHER UI DIFFER dialog deletion', expect='crashed')
special('COPY close uncredited', 'world_native.copy', {}, 1, err='COPY UI DIFFER close', expect='crashed')
special('COMPLEXITY close side=0 (retail)', 'world_native.complexity', {}, 1, err='COMPLEXITY UI DIFFER close case=1 step=2 side=0 notify=0', expect='crashed')
special('COMPLEXITY close side=1', 'world_native.complexity', {}, 1, err='COMPLEXITY UI DIFFER close case=1 step=2 side=1 notify=0', expect='caught')
special('FACILITIES font side=0', 'world_native.facilities', {}, 1, err='FACILITIES UI DIFFER font cycle=0 side=0 constructs=1/1 destroys=1/1', expect='crashed')
special('FACILITIES font side=1', 'world_native.facilities', {}, 1, err='FACILITIES UI DIFFER font cycle=0 side=1 constructs=1/1 destroys=1/1', expect='caught')
special('TIME ownership', 'world_native.time', {}, 1, err='TIME UI DIFFER ownership', expect='crashed')
special('TIME UI FAULT beside a paired record', 'world_native.time', {}, 1,
        err='TIME UI DIFFER cycle=1 case=2 step=3 state=1 controls=0 callbacks=0\nTIME FAULT side=1 code=c0000005', expect='crashed')
special('ADVANCED ownership with pointer', 'world_native.advanced', {}, 1, err='ADVANCED UI DIFFER ownership 0x1234', expect='crashed')
special('ADVANCED answer step, exit 1', 'world_native.advanced', {}, 1, err='ADVANCED UI DIFFER answer step=4', expect='caught')
# WORLD UI: the existing init record
INIT = 'INIT DIFFER case=2 retail=%s ours=%s expected=%s'
special('WORLD init: retail=expected, ours differs', 'world_ui', {}, 1, err='WORLD ' + INIT % ('a b', 'c', 'a b'), expect='caught')
special('WORLD init: bad retail transcript', 'world_ui', {}, 1, err='WORLD ' + INIT % ('x', 'c', 'a b'), expect='crashed')
special('WORLD init: ours equal to retail', 'world_ui', {}, 1, err='WORLD ' + INIT % ('a', 'a', 'a'), expect='crashed')
special('WORLD init: bad retail beside a paired record', 'world_ui', {},  1,
        err='WORLD UI DIFFER cycle=0 case=1 step=2 state=1 controls=0 callbacks=0 pixels=1/1\n' + 'WORLD ' + INIT % ('x', 'c', 'a'), expect='crashed')
for site in ('alerts_ui', 'views_ui', 'help_ui', 'sim_ui'):
    special('%s init: retail=expected, ours differs' % site, site, {}, 1, err=INIT % ('ok', 'bad', 'ok'), expect='caught')
    special('%s init: bad retail transcript' % site, site, {}, 1, err=INIT % ('bad', 'bad2', 'ok'), expect='crashed')
special('ALERTS UI pixel witness', 'alerts_ui', {}, 1, err='UI DIFFER case=3\nRETAIL:\nx\nOURS:\ny\nfirst pixel difference byte=5 values=1/2',
        expect='caught', witness='first pixel difference')
special('ALERTS UI pixel witness missing', 'alerts_ui', {}, 1, err='UI DIFFER case=3', expect='crashed', witness='first pixel difference')
special('ALERTS UI init witness with only a UI record', 'alerts_ui', {}, 1, err='UI DIFFER case=3', expect='crashed', witness='INIT DIFFER')
special('VIEWS UI init witness', 'views_ui', {}, 1, err=INIT % ('ok', 'bad', 'ok'), expect='caught', witness='INIT DIFFER')
# gauges
special('gauge initial line alone', 'gauge', {'gauge': 'learchrn'}, 1, err='LEARCHRN initial image/resource mismatch', expect='crashed')
special('gauge initial line with its paired data difference', 'gauge', {'gauge': 'learchrn'}, 1,
        err='LEARCHRN fn 0x4010 case 0 data+0x4: 0x1 != 0x2\nLEARCHRN initial image/resource mismatch', expect='caught')
special('gauge another gauge\'s data difference', 'gauge', {'gauge': 'learchrn'}, 1,
        err='OTHER fn 0x4010 case 0 data+0x4: 0x1 != 0x2\nLEARCHRN initial image/resource mismatch', expect='crashed')
special('warning initial failure alone', 'gauges', {}, 1, err='initial data/bitmap comparison failed', expect='crashed')
special('warning initial failure with the scenario 0 op 0 data witness', 'gauges', {}, 1,
        err='scenario 0 op 0 .data+0x4: 0x1 != 0x2\ninitial data/bitmap comparison failed', expect='caught')
special('warning bare load failure', 'gauges', {}, 1, err='cannot load x.dll: 193', expect='crashed')
special('warning gauge fault (exit 2)', 'gauges', {}, 2, err='gauge fault 0xc0000005 at 0x1', expect='crashed')
special('suction clamp mismatch', 'gauges', {}, 1, err='clamp mismatch: input 4000 pc 0 rc 0: 1 != 2', expect='caught')
special('suction retail side 0 callback', 'gauges', {}, 1, err='scenario 1 op 2 side 0 callback mismatch', expect='crashed')
# CONTROLS (equivalence needs a clean, complete, zero-difference run)
special('CONTROLS clean equivalent', 'controls', {}, 0, out='controlsdiff: 2000 scenarios, 0 differ', expect='equivalent', equiv=True)
special('CONTROLS equivalent, fatal in stdout', 'controls', {}, 0, out='controlsdiff: 2000 scenarios, 0 differ\nFAULT scenario=3 op=1 (x) side=1 code=0', expect='crashed', equiv=True)
special('CONTROLS equivalent, fixture failure in stderr', 'controls', {}, 0, out='controlsdiff: 2000 scenarios, 0 differ', err='fixture failed at x.c:9, scenario 1', expect='crashed', equiv=True)
special('CONTROLS equivalent, completion missing', 'controls', {}, 0, out='', expect='crashed', equiv=True)
special('CONTROLS equivalent, harness crash', 'controls', {}, -11, out='controlsdiff: 2000 scenarios, 0 differ', expect='crashed', equiv=True)
special('CONTROLS nonzero summary on exit 0', 'controls', {}, 0, out='controlsdiff: 2000 scenarios, 3 differ', expect='crashed', equiv=True)
# MDL crash equivalents
special('MDL crash equivalent needs a clean completion', 'mdl_crash', {'model': 'CESSNA182S_C'}, 0, out='', expect='crashed', equiv=True)
special('MDL crash other model', 'mdl_crash', {'model': 'EXTRA300S_C'}, 1, err='orig/Models/CESSNA182S_C.MDL vector 4: crash state +0x10', expect='crashed')
special('MDL crash ESP imbalance is not a difference', 'mdl_crash', {'model': 'CESSNA182S_C'}, 1, err='orig/Models/CESSNA182S_C.MDL vector 4: ESP imbalance +0x1', expect='crashed')
special('MDL crash load failure is not a difference', 'mdl_crash', {'model': 'CESSNA182S_C'}, 1, err='orig/Models/CESSNA182S_C.MDL vector 0: load retail UTIL +0x7e', expect='crashed')
# SIM1 slots and reasons
special('SIM1 wrong slot', 'sim1', {'slot': 'slot=18', 'reasons': 'output/guards'}, 1, out='SIM1 vector=3 slot=28 fp-mode=1 side=1 seed=53494d31: output/guards +1c', expect='crashed')
special('SIM1 wrong reason', 'sim1', {'slot': 'slot=18', 'reasons': 'output/guards'}, 1, out='SIM1 vector=3 slot=18 fp-mode=1 side=1 seed=53494d31: x87 +1c', expect='crashed')
special('SIM1 reason tuple', 'sim1', {'slot': 'slot=30', 'reasons': ('output/guards', 'x87')}, 1, out='SIM1 vector=3 slot=30 fp-mode=1 side=1 seed=53494d31: x87 status +1c', expect='caught')
special('SIM1 AIR PASS line', 'sim1', {}, 1, out='SIM1 vector=3 slot=18 fp-mode=1 side=1 seed=53494d31: state +1c\nPASS: x', expect='crashed')
special('SIM1 bare side field', 'sim1', {}, 1, out='something side=1', expect='crashed')
special('SIM1 exception record', 'sim1', {}, 1, out='SIM1 exception=c0000005 address=0x1\nSIM1 vector=3 slot=18 fp-mode=1 side=1 seed=53494d31: unexpected exception +0', expect='crashed')
# render
for tail, why in ((RENDER[:3] + RENDER[4:], 'no retail repeat line'), (RENDER[:4] + ['retail against ours:   identical'], 'no frame difference'),
                  ([RENDER[0], RENDER[1], 'ours: exit 1, 600 lines, frame end 00000258'] + RENDER[3:], 'a game that did not exit 0'),
                  ([RENDER[0], RENDER[1], 'ours: exit 0, 600 lines, frame end 00000001'] + RENDER[3:], 'a game that did not reach the end')):
    special('render: %s' % why, 'render', {'end': '00000258'}, 1, out='\n'.join(tail), expect='crashed')
special('render: complete', 'render', {'end': '00000258'}, 1, out='\n'.join(RENDER), expect='caught')
special('render: exit 0', 'render', {'end': '00000258'}, 0, out='\n'.join(RENDER), expect='crashed')
# MP_DIALOG predicates (functions, not lanes): see check_break_verdicts.py
# --- review round: shared drawing helper, %#x zeros, x87 reasons, SIMSUI trace, ambiguous reasons, clean formats ---
for suite in ('polygons', 'gouraud', 'fills'):
    special('HG2D drawing register record from the %s suite' % suite, 'hg2d', {'suite': suite}, 1, out=HG['drawing'], expect='caught')
special('gauges zero .data witness', 'gauges', {}, 1, err='scenario 0 op 0 .data+0x4c: 0 != 0x1', expect='caught')
special('gauges zero offset and second value', 'gauges', {}, 1, err='scenario 0 op 0 .data+0: 0x1 != 0', expect='caught')
special('gauge collection zero data witness with the initial line', 'gauge', {'gauge': 'learchrn'}, 1,
        err='LEARCHRN fn 0x4010 case 0 data+0: 0 != 0x1\nLEARCHRN initial image/resource mismatch', expect='caught')
FNEQ = 'LEARCHRN fn 0x4010 case 3 mismatch: eax 1/1 fp 0:0/0:0 status 0/0 calls 1/1'
special('gauge fn record with every printed pair equal (retail stack failure)', 'gauge', {'gauge': 'learchrn'}, 1, err=FNEQ, expect='crashed')
special('gauge fn record with equal pairs and a paired data line', 'gauge', {'gauge': 'learchrn'}, 1,
        err=FNEQ + '\nLEARCHRN fn 0x4010 case 3 data+0x4: 0x1 != 0x2', expect='caught')
for kind in ('control', 'status', 'tags', 'live value'):
    special('SIM1 x87 %s' % kind, 'sim1', {'slot': 'slot=38', 'reasons': 'x87'}, 1,
            out='SIM1 vector=3 slot=38 fp-mode=1 side=1 seed=53494d31: x87 %s +1c' % kind, expect='caught')
    special('SIM1 vector-bitcopy tuple, x87 %s' % kind, 'sim1', {'slot': 'slot=30', 'reasons': ('output/guards', 'x87')}, 1,
            out='SIM1 vector=3 slot=30 fp-mode=1 side=1 seed=53494d31: x87 %s +1c' % kind, expect='caught')
special('SIMSUI watchdog trace alone does not veto a genuine difference', 'simsui', {}, 1,
        err='timeout side=0 eip=401000\n' + RVA_OP + '\nRETAIL:\nok\nOURS:\nok', expect='caught')
special('SIMSUI standalone timeout in a side log', 'simsui', {}, 1, err=RVA_OP + '\nRETAIL:\nok\nOURS:\ntimeout\n', expect='crashed')
special('MDL crash attach writes is uncredited', 'mdl_crash', {'model': 'CESSNA182S_C'}, 1, err='orig/Models/CESSNA182S_C.MDL vector 4: attach writes +0x1', expect='crashed')
special('MDL crash leading canary is uncredited', 'mdl_crash', {'model': 'CESSNA182S_C'}, 1, err='orig/Models/CESSNA182S_C.MDL vector 4: leading canary +0x1', expect='crashed')
special('MDL crash trailing canary is uncredited', 'mdl_crash', {'model': 'CESSNA182S_C'}, 1, err='orig/Models/CESSNA182S_C.MDL vector 4: trailing canary +0x1', expect='crashed')
special('MDL crash clean line of another model', 'mdl_crash', {'model': 'CESSNA182S_C'}, 0, out='EXTRA300S_C.MDL: decompiled, 2000 scenarios, 0 differences (relocate)', expect='crashed', equiv=True)
special('MDL crash clean line of another mode', 'mdl_crash', {'model': 'CESSNA182S_C'}, 0, out='CESSNA182S_C.MDL: decompiled, 2000 scenarios, 0 differences (direct)', expect='crashed', equiv=True)
special('CONTROLS clean line without the scenario count', 'controls', {}, 0, out='controlsdiff: 0 differ', expect='crashed', equiv=True)
special('CONTROLS positive without the scenario count', 'controls', {}, 1, out='controlsdiff: 3 differ', expect='crashed')
special('WORLD init-only summary is not a clean UI run', 'world_ui', {}, 0, out='WORLD native module init: 4 cases, 0 differ', expect='crashed', equiv=True)
special('MPCHAT UI fault beside a positive', 'mpchat_ui', {}, 1,
        err='MPCHAT UI FAULT case=1 side=0 phase=2 code=c0000005 pc=0x1\nMPCHAT UI DIFFER cycle=1 case=2 phase=3 initial state=1 pixels=10/10', expect='crashed')
special('WORLD lifetime fault beside a positive', 'world_life', {}, 1,
        err='FAULT c0000005 at 0x401000 side=1 scenario=3 op=1 throw=0\n' + LIFE, expect='crashed')
special('MP_DIALOG UI FAIL beside a positive', 'help_ui', {}, 1,
        err='MP_DIALOG UI FAIL side=1 case=2: x\nHELP UI DIFFER case=1 phase=2 controls=0 callbacks=1 pixels=3/3', expect='crashed')

SPECIAL = S

