#!/usr/bin/env python3
"""Require actual retail mismatches for booster-class lifetime mutations."""
import break_verdict as bv
import break_select
import module_flags
from pathlib import Path
import os
import subprocess

break_select.Sel('world_booster_life_breaks.py', '(no arguments)').none()
root = Path(__file__).resolve().parent.parent
output_dir = root / 'bin/world-diff/booster-life-breaks'
output_dir.mkdir(parents=True, exist_ok=True)
source_text = (root / 'src/world/world_booster_objects.c').read_text()
mutations = (
    ('constructor-control', 'state.constructed < sizeof(s_booster_controls) / sizeof(s_booster_controls[0])',
     'state.constructed + 1 < sizeof(s_booster_controls) / sizeof(s_booster_controls[0])'),
    ('base-destructor', 's_object_services->destroy(state->object, WORLD_BOOSTER_BASE_DTOR);', '(void)state;'),
    ('delete-flag', 'if (flags & 1)', 'if (flags & 2)'),
    ('allocation-cleanup', 's_object_services->dialog_delete(state->object);', 's_object_services->ui_delete(state->object);'),
    ('factory-parent', 'create(object, 0x6ab, NULL)', 'create(object, 0x6ab, (void *)parent)'),
    ('create-message', 'if (!s_object_services->create', 'if (s_object_services->create'),
    ('typed-catch-cleanup', 'world_factory_cleanup(&state->frame);', 'state->live = 0; world_factory_cleanup(&state->frame);'),
    ('factory-ownership', 'state.live = 0;\n    if (!s_object_services->create',
     'state.live = 1;\n    if (!s_object_services->create'),
    ('ddx-omission', 'index < sizeof(s_booster_ddx) / sizeof(s_booster_ddx[0])',
     'index + 1 < sizeof(s_booster_ddx) / sizeof(s_booster_ddx[0])'),
    ('help-command', '"fs98.hlp", 12,', '"fs98.hlp", 10,'),
    ('context-result', '    return 1;', '    return 0;'),
    ('post-destroy-delete', 'vtable[1])(object, 1);', 'vtable[1])(object, 0);'),
    ('cancel-answer', 'WORLD_U32(descriptor, 0) = 0;', 'WORLD_U32(descriptor, 0) = 1;'),
)
# mode `forwarded`'s own checks of the factories 0x223f1780 and 0x223f1850; each must be what reports it
forwarded_mutations = (
    ('second-cleanup', 'world_factory_cleanup(&state->frame);\n        s_object_services',
     'world_factory_cleanup(&state->frame);\n        s_object_services->dialog_delete(state->object);\n        s_object_services',
     'cleanups, not 1 and'),
    ('wrong-exit-object', 's_object_services->exit_cleanly(exception);',
     's_object_services->exit_cleanly((uint8_t *)exception + 4);', 'the exit service got'),
    ('missing-exit', 'world_exception_pointer(record, &exception)) {',
     'world_exception_pointer(record, &exception) && !exception) {', ': 0 exit calls'),
)
for name, before, after, mode, says in ([(*row, 'typed', '') for row in mutations]
                                        + [(*row[:3], 'forwarded', row[3]) for row in forwarded_mutations]):
    if source_text.count(before) != 1:
        raise SystemExit(f'{name}: mutation anchor is not unique')
    source_path = output_dir / f'{name}.c'
    executable = output_dir / f'{name}.exe'
    source_path.write_text(source_text.replace(before, after))
    subprocess.run(['i686-w64-mingw32-gcc', *module_flags.FLAGS, '-std=c99', '-Itools/difftest', '-O2', '-Wall', '-Wextra', '-Werror', '-Isrc/world',
                    '-o', str(executable), 'tools/difftest/worldboosterlifediff.c', str(source_path),
                    '-lntdll'], cwd=root, check=True)
    result = subprocess.run(['wine', str(executable), '32', '0x4a971b63', mode],
                            cwd=root, env=os.environ.copy(), capture_output=True,
                            text=True, timeout=120)
    (output_dir / f'{name}.log').write_text(result.stdout + result.stderr)
    if not bv.lane('world_life').caught(result.returncode, result.stdout, result.stderr) or says not in result.stderr:
        raise SystemExit(f'{name}: no actual difference (exit {result.returncode})\n{result.stderr}')
    print(f'{name}: detected', flush=True)
print(f'World booster lifetime: {len(mutations)} / {len(mutations)} mutations detected')
print(f'World booster factories, mode forwarded: {len(forwarded_mutations)} / {len(forwarded_mutations)} mutations detected')
