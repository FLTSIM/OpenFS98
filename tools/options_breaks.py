#!/usr/bin/env python3
"""Break src/options/ on purpose and check optionseventsdiff reports each break.

    python3 -B tools/options_breaks.py [scenarios] [name...]

Only a reported DIFFER counts as caught: a build failure, a fault or a timeout does not.
Run from a frozen copy of the tree if the sources may change meanwhile, as
tools/flights_breaks.py says for Flights.

Left out as proven equivalent (and the like in Save video and Flight video, whose
descriptor and vtable reads cannot be moved past a call): Video message's OnCancel reading the descriptor or the
vtable after its stores (to +0x13f8 and the descriptor's answer, neither of which is
either, and no call comes between); and OnOK's cut tested with > for >= (at 0x35 characters
the byte it clears is already the terminator); and Flight video's validate leaving its name
buffer unzeroed past the first byte (it is read only as a string, and GetWindowText always
terminates what it writes); and Logbook entry's OnInitDialog ignoring its part test (the
part is MAIN's block + 0x54, never null); and the Logbook reading MAIN's block once for
all of a row's fields rather than for each (no call comes between the reads); its rows
font's guard set with 3 for 2 (bit 1 is always set by then); and its first measure of the
rows list left out (OPT-6: overwritten before anything reads it); and a graph factory's
frame ended after its block's store rather than before (no call comes between); and
Preferences' Display page reading its box's state before its first combo's pick rather than
after (CB_GETCURSEL cannot change a check box's state word); and the Sound page rounding a
slider's product to double before _ftol (equivalent while the x87 runs at 53 bits, as MSVC's
runtime sets it in the game and the harness), or a volume to double before its sign (a
multiplication by 1 or -1 is exact); Customise controls' reverse box testing a scale
with >= 0 for > 0 (negating 0 is 0); and its OK dropping one of the pages' empty reads; and the mouse's axis tested signed (the
page only ever sets it to 0..2; a negative one loops the axes routine through memory); the Keys page testing the device
chosen != 0 for > 0 (only 0 or a joystick's number is ever stored), and SB_LEFT going to 0
rather than the range's minimum (the clamp that follows brings it back).
"""
import break_verdict as bv
import break_select
import module_flags
import break_pool
import break_build_only as bo
import os
from pathlib import Path
import subprocess
import sys

UNITS = ('events', 'objects', 'video', 'videos', 'logbook', 'book', 'graphs', 'analysis', 'replay', 'demo', 'display', 'prefs', 'controls', 'keys')
# the two exchange macros, each whole: their loops are alike
PLAIN = '''    uint32_t index; \\
    for (index = 0; (int32_t)index < (int32_t)s_ddx_count_##name; ++index) \\
        s_services->ddx_control(exchange, s_ddx_##name[index][1], \\
                                AT(object, s_ddx_##name[index][0])); \\
}
OPTIONS_CLASS(video_finished)'''
BASE = '''    s_services->base_exchange(object, exchange); \\
    for (index = 0; (int32_t)index < (int32_t)s_ddx_count_##name; ++index) \\
        s_services->ddx_control(exchange, s_ddx_##name[index][1], \\
                                AT(object, s_ddx_##name[index][0])); \\'''
EVENTS = [
    # the shared helpers
    ('disable-window', 'enable_window(D32(object, 0x20), 0)', 'enable_window(D32(object, 0x20), 1)'),
    ('enable-window', 'enable_window(D32(object, 0x20), 1)', 'enable_window(D32(object, 0x20), 0)'),
    ('disable-handle', 'enable_window(D32(object, 0x20), 0)', 'enable_window(D32(object, 0x24), 0)'),
    ('post-destroy-flags', '))(object, 1);\n}', '))(object, 0);\n}'),
    ('post-destroy-slot', 'PTR(PTR(object, 0), 4))(object, 1)', 'PTR(PTR(object, 0), 8))(object, 1)'),
    ('post-destroy-null', '    if (object) ((void *(TC', '    if (object || !object) ((void *(TC'),
    ('no-error-value', '{ (void)object; return 0; }', '{ (void)object; return 1; }'),
    ('check-argument', 'return ((fs98_options_check_fn)PTR(descriptor, 4))(descriptor);',
     'return ((fs98_options_check_fn)PTR(descriptor, 4))(object);'),
    ('check-slot', 'return ((fs98_options_check_fn)PTR(descriptor, 4))(descriptor);',
     'return ((fs98_options_check_fn)PTR(descriptor, 8))(descriptor);'),
    ('check-value', 'return ((fs98_options_check_fn)PTR(descriptor, 4))(descriptor);',
     'return !((fs98_options_check_fn)PTR(descriptor, 4))(descriptor);'),
    # help and the data exchange
    ('help-command', 's_help_file, 0xc,', 's_help_file, 0xd,'),
    ('help-window', 'win_help(D32(info, 0xc)', 'win_help(D32(info, 0x8)'),
    ('help-table', 's_help_file, 0xc, s_help_##name);', 's_help_file, 0xc, s_help_##name + 2);'),
    ('context-command', 's_help_file, 0xa,', 's_help_file, 0xb,'),
    ('context-return', '    return 1; \\\n}\n/* DoDataExchange', '    return 0; \\\n}\n/* DoDataExchange'),
    ('ddx-control-id', PLAIN, PLAIN.replace('s_ddx_##name[index][1],', 's_ddx_##name[index][1] ^ 1,')),
    ('ddx-offset', PLAIN, PLAIN.replace('AT(object, s_ddx_##name[index][0])', 'AT(object, s_ddx_##name[index][0] + 4)')),
    ('ddx-count', PLAIN, PLAIN.replace('(int32_t)s_ddx_count_##name;', '(int32_t)s_ddx_count_##name - 1;')),
    ('base-ddx-control-id', BASE, BASE.replace('s_ddx_##name[index][1],', 's_ddx_##name[index][1] ^ 1,')),
    ('base-ddx-count', BASE, BASE.replace('(int32_t)s_ddx_count_##name;', '(int32_t)s_ddx_count_##name - 1;')),
    ('base-ddx-skipped', BASE, BASE.replace('    s_services->base_exchange(object, exchange); \\\n', '')),
    ('base-ddx-last', BASE, BASE.replace('    s_services->base_exchange(object, exchange); \\\n', '').replace(
        'AT(object, s_ddx_##name[index][0])); \\', 'AT(object, s_ddx_##name[index][0])); \\\n    s_services->base_exchange(object, exchange); \\')),
    # the logbook exchanges: controls, then each CString and its limit
    ('texts-id', 's_services->ddx_text(exchange, texts[index][1],', 's_services->ddx_text(exchange, texts[index][1] ^ 1,'),
    ('texts-limit', '(int32_t)texts[index][2]);', '(int32_t)texts[index][2] + 1);'),
    ('texts-order', '        s_services->ddx_text(exchange, texts[index][1], AT(object, texts[index][0]));\n        s_services->ddv_max_chars(exchange, AT(object, texts[index][0]), (int32_t)texts[index][2]);',
     '        s_services->ddv_max_chars(exchange, AT(object, texts[index][0]), (int32_t)texts[index][2]);\n        s_services->ddx_text(exchange, texts[index][1], AT(object, texts[index][0]));'),
    ('texts-controls-first', '    for (index = 0; index < count; ++index)\n        s_services->ddx_control(exchange, controls[index][1], AT(object, controls[index][0]));\n    for (index = 0; index < text_count; ++index) {',
     '    for (index = 0; index < text_count; ++index) {'),
    ('add-logbook-name-limit', '{{0x1400, 0x11a4, 0xf0}}', '{{0x1400, 0x11a4, 0xef}}'),
    ('entry-date-limit', '{0x1ca0, 0x1199, 8}', '{0x1ca0, 0x1199, 6}'),
    ('entry-remarks-limit', '{0x1c9c, 0x1198, 0x18}', '{0x1c9c, 0x1198, 0x19}'),
    ('entry-times-order', '{0x1c90, 0x1194, 6}, {0x1c94, 0x1195, 6}', '{0x1c94, 0x1195, 6}, {0x1c90, 0x1194, 6}'),
]
OBJECTS = [
    ('constructor-template', 'dialog_construct(object, state.class_info->template, parent)',
     'dialog_construct(object, state.class_info->template + 1, parent)'),
    ('constructor-parent', 'dialog_construct(object, state.class_info->template, parent)',
     'dialog_construct(object, state.class_info->template, 0)'),
    ('constructor-member-import', 's_services->construct((uint8_t *)object + control->offset, control->constructor);',
     's_services->construct((uint8_t *)object + control->offset, control->destructor);'),
    ('constructor-member-count', 'while (state.constructed < state.class_info->count) {',
     'while (state.constructed + 1 < state.class_info->count) {'),
    ('destructor-member-import', 's_services->destroy((uint8_t *)state->object + control->offset, control->destructor);',
     's_services->destroy((uint8_t *)state->object + control->offset, control->constructor);'),
    ('destructor-base', '        else s_services->dialog_destroy(state->object);', '        else (void)0;'),
    ('delete-flag', '    if (flags & 1) s_services->ui_delete(object);', '    if (flags & 2) s_services->ui_delete(object);'),
    ('delete-return', '    return object; \\\n} \\\nuint32_t', '    return 0; \\\n} \\\nuint32_t'),
    ('factory-size', 'allocate(class_info->size)', 'allocate(class_info->size + 4)'),
    ('factory-descriptor-always', '        if (class_info->descriptor)\n            *(void', '        if (1)\n            *(void'),
    ('factory-descriptor-value', '            *(void *volatile *)((uint8_t *)object + class_info->descriptor) = descriptor;\n        state.live = 0;',
     '            *(void *volatile *)((uint8_t *)object + class_info->descriptor) = 0;\n        state.live = 0;'),
    ('factory-module', 'D32(object, 0x80) = s_module;', 'D32(object, 0x84) = s_module;'),
    ('factory-create-template', 's_services->create(object, class_info->template, 0) == 0',
     's_services->create(object, class_info->template + 1, 0) == 0'),
    ('factory-show', 's_services->show(object, 1);', 's_services->show(object, 5);'),
    ('factory-order', '    if (s_services->create(object, class_info->template, 0) == 0) {', '    s_services->show(object, 1);\n    if (s_services->create(object, class_info->template, 0) == 0) {'),
    ('factory-create-failed', 'class_info->template, 0) == 0) {', 'class_info->template, 0) != 0) {'),
    ('factory-create-text', '"CDisplayOptions::Create() failed", 0, 0);', '"CDisplayOptions::Create() failed", 0, 1);'),
    ('factory-prefs-text', '"CPreferences::Create() failed", 0, 0);', '"CPreferences:Create() failed", 0, 0);'),
    ('display-destructor-vtable', '    if (kind == FS98_OPTIONS_DISPLAY || kind == FS98_OPTIONS_PREFS || kind == FS98_OPTIONS_CONTROLS)\n        PTR(object, 0) = s_vtables[kind];\n', ''),
    ('display-constructor-notify', '    if (kind == FS98_OPTIONS_DISPLAY) D32(object, 0x21ac) = 0;\n', ''),
    ('factory-return', 'return D32(object, 0x20);', 'return D32(object, 0x1c);'),
    ('graph-factory-module', '        state.live = 0;\n        *(void *volatile *)((uint8_t *)object + class_info->descriptor) = descriptor;\n    } else {',
     '        state.live = 0;\n        *(void *volatile *)((uint8_t *)object + class_info->descriptor) = descriptor;\n        D32(object, 0x80) = s_module;\n    } else {'),
    ('landing-constructor-caption', '    if (kind == FS98_OPTIONS_LANDING) D32(object, 0x10e0) = 1;', '    if (kind == FS98_OPTIONS_LANDING) D32(object, 0x10e0) = 0;'),
    ('manoeuvre-constructor-label', '    if (kind == FS98_OPTIONS_MANOEUVRE) D32(object, 0x1440) = 0;', '    (void)0;'),
    ('replay-constructor-speed', '    if (kind == FS98_OPTIONS_REPLAY) D32(object, 0x1a34) = 0;', '    (void)0;'),
    ('scroll-vtable-destroy', '        if (control->destructor == SCROLL_DESTROY) PTR((uint8_t *)state->object + control->offset, 0) = s_scroll_vtable;', '        (void)0;'),
    ('spin-vtable-destroy', '        if (control->destructor == SPIN_DESTROY) PTR((uint8_t *)state->object + control->offset, 0) = s_spin_vtable;', '        (void)0;'),
    ('entry-constructor-strings', 'for (at = 0x1c90; at <= 0x1ca0; at += 4)', 'for (at = 0x1c90; at < 0x1ca0; at += 4)'),
]
ACCEPT_BODY = '''    D32(object, 0x13f8) = 1;
    SERVICES->get_window_text(AT(object, 0x10e0), buffer, MESSAGE_ROOM);
    for (length = 0; buffer[length]; ++length) {}
    if (length >= 0x35) buffer[0x35] = 0;
    for (length = 0; buffer[length]; ++length) {}
    if (SERVICES->is_lead_byte(length ? (signed char)buffer[length - 1] : 0) && length)
        buffer[length - 1] = 0;
    message = (char *)PTR(object, 0x10dc) + 8;
'''
# the descriptor read before the calls that may swap it, not after
ACCEPT_BODY_EARLY = '''    message = (char *)PTR(object, 0x10dc) + 8;
''' + ACCEPT_BODY.replace('''    message = (char *)PTR(object, 0x10dc) + 8;
''', '')
VIDEO = [
    # the shared pieces of OnInitDialog
    ('skin-resource', '        object, 0x14f, module, 0xf);', '        object, 0x150, module, 0xf);'),
    ('skin-flags', '        object, 0x14f, module, 0xf);', '        object, 0x14f, module, 0xe);'),
    ('skin-slot', 'PTR(PTR(object, 0), 0xe4))(', 'PTR(PTR(object, 0), 0xe8))('),
    ('button-bitmap', 'AT(object, 0x610), 0x132,', 'AT(object, 0x610), 0x133,'),
    ('button-fonts', 'SERVICES->init_button(AT(object, at), AT(object, 0x5a0), AT(object, 0x610),',
     'SERVICES->init_button(AT(object, at), AT(object, 0x610), AT(object, 0x5a0),'),
    ('button-position', 'fs98_options_resource_module(), 1, 1, empty);', 'fs98_options_resource_module(), 0, 0, empty);'),
    ('button-color', '1, 0xffffffff,\n                          fs98_options_resource_module()', '1, 0xfffffffe,\n                          fs98_options_resource_module()'),
    ('button-rect', 'struct fs98_options_rect empty = {0, 0, 0, 0};', 'struct fs98_options_rect empty = {0, 0, 1, 0};'),
    # Video finished
    ('finished-base-init', '    SERVICES->base_init(object);\n    if (!skin(object, fs98_options_resource_module())) return 0;\n    button(object, 0x1194);',
     '    if (!skin(object, fs98_options_resource_module())) return 0;\n    button(object, 0x1194);'),
    ('finished-skin-fails', '    if (!skin(object, fs98_options_resource_module())) return 0;\n    button(object, 0x1194);',
     '    skin(object, fs98_options_resource_module());\n    button(object, 0x1194);'),
    ('finished-button', 'button(object, 0x1194);', 'button(object, 0x1190);'),
    ('finished-text', 'init_text(AT(object, 0x10dc), AT(object, 0x220));', 'init_text(AT(object, 0x10dc), AT(object, 0x290));'),
    ('finished-order', '    button(object, 0x1194);\n    SERVICES->init_text(AT(object, 0x10dc), AT(object, 0x220));',
     '    SERVICES->init_text(AT(object, 0x10dc), AT(object, 0x220));\n    button(object, 0x1194);'),
    ('finished-return', '    SERVICES->init_text(AT(object, 0x10dc), AT(object, 0x220));\n    return 1;',
     '    SERVICES->init_text(AT(object, 0x10dc), AT(object, 0x220));\n    return 0;'),
    ('finished-accept-slot', '((void (TC *)(void *))PTR(PTR(object, 0), 0xec))(object);\n}\n\n/* ---- Video message',
     '((void (TC *)(void *))PTR(PTR(object, 0), 0xe8))(object);\n}\n\n/* ---- Video message'),
    # Video message: populate and OnInitDialog
    ('populate-null', '    if (PTR(object, 0x10dc) == 0) return 0;', '    if (PTR(object, 0x10dc) == (void *)1) return 0;'),
    ('populate-text', 'set_window_text(AT(object, 0x10e0), fs98_options_empty_text);', 'set_window_text(AT(object, 0x10e0), " ");'),
    ('populate-return', '    SERVICES->set_window_text(AT(object, 0x10e0), fs98_options_empty_text);\n    return 1;',
     '    SERVICES->set_window_text(AT(object, 0x10e0), fs98_options_empty_text);\n    return 0;'),
    ('message-skin-fails', '    if (!skin(object, fs98_options_resource_module())) return 0;\n    button(object, 0x12fc);',
     '    if (!skin(object, fs98_options_resource_module())) return 1;\n    button(object, 0x12fc);'),
    ('message-button-order', '    button(object, 0x12fc);\n    button(object, 0x1200);', '    button(object, 0x1200);\n    button(object, 0x12fc);'),
    ('message-label', 'init_text(AT(object, 0x1148), AT(object, 0x220));', 'init_text(AT(object, 0x1148), AT(object, 0x370));'),
    ('message-edit-font', 'SERVICES->base_font(2), 0xffffff, 0, 0xff0000,', 'SERVICES->base_font(1), 0xffffff, 0, 0xff0000,'),
    ('message-edit-colors', 'SERVICES->base_font(2), 0xffffff, 0, 0xff0000,', 'SERVICES->base_font(2), 0xffffff, 0, 0xff00,'),
    ('message-edit-label', '                        AT(object, 0x1148), 0);', '                        AT(object, 0x1200), 0);'),
    ('message-limit', 'EM_LIMITTEXT, MESSAGE_ROOM, 0);', 'EM_LIMITTEXT, MESSAGE_ROOM + 1, 0);'),
    ('message-limit-window', 'send_message(D32(object, 0x1100), EM_LIMITTEXT', 'send_message(D32(object, 0x10e0), EM_LIMITTEXT'),
    ('message-focus', 'if (fs98_options_video_message_populate(object)) SERVICES->set_focus(AT(object, 0x10e0));',
     'fs98_options_video_message_populate(object); SERVICES->set_focus(AT(object, 0x10e0));'),
    ('message-init-return', '    if (fs98_options_video_message_populate(object)) SERVICES->set_focus(AT(object, 0x10e0));\n    return 0;',
     '    if (fs98_options_video_message_populate(object)) SERVICES->set_focus(AT(object, 0x10e0));\n    return 1;'),
    # Video message: OnOK
    ('accept-state', '    D32(object, 0x13f8) = 1;', '    D32(object, 0x13f8) = 2;'),
    ('accept-room', 'buffer, MESSAGE_ROOM);', 'buffer, MESSAGE_ROOM - 1);'),
    ('accept-cut', '    if (length >= 0x35) buffer[0x35] = 0;', '    if (length > 0x36) buffer[0x35] = 0;'),
    ('accept-cut-at', '    if (length >= 0x35) buffer[0x35] = 0;', '    if (length >= 0x35) buffer[0x34] = 0;'),
    ('accept-lead-byte', 'if (SERVICES->is_lead_byte(length ? (signed char)buffer[length - 1] : 0) && length)',
     'if (SERVICES->is_lead_byte(length ? (unsigned char)buffer[length - 1] : 0) && length)'),
    ('accept-lead-byte-kept', '        buffer[length - 1] = 0;\n    message', '        (void)0;\n    message'),
    ('accept-message-at', 'message = (char *)PTR(object, 0x10dc) + 8;', 'message = (char *)PTR(object, 0x10dc) + 9;'),
    ('accept-descriptor-early', ACCEPT_BODY, ACCEPT_BODY_EARLY),
    ('accept-check-skipped', 'if (fs98_options_check(object) == 0 || fs98_options_no_error(object) == 0) {',
     'if (fs98_options_no_error(object) == 0) {'),
    ('accept-check-fails-closed', 'if (fs98_options_check(object) == 0 || fs98_options_no_error(object) == 0) {',
     'if (fs98_options_check(object) == 0) {'),
    ('accept-answer', '        D32(PTR(object, 0x10dc), 0) = 1;', '        D32(PTR(object, 0x10dc), 0) = 2;'),
    ('accept-close-slot', '        ((void (TC *)(void *))PTR(PTR(object, 0), 0xec))(object);\n    }\n}',
     '        ((void (TC *)(void *))PTR(PTR(object, 0), 0xe8))(object);\n    }\n}'),
    # Video message: OnCancel
    ('cancel-state', '    D32(object, 0x13f8) = 2;', '    D32(object, 0x13f8) = 1;'),
    ('cancel-answer', '    descriptor[0] = 0;', '    descriptor[0] = 1;'),
    ('cancel-slot', '((void (TC *)(void *))PTR(vtable, 0xec))(object);', '((void (TC *)(void *))PTR(vtable, 0xe8))(object);'),
]
VIDEOS = [
    # the CNotify
    ('notify-delete-flag', '    if (flags & 1) SERVICES->ui_delete(notify);', '    if (flags & 2) SERVICES->ui_delete(notify);'),
    ('notify-delete-destroy', '    SERVICES->notify_destroy(notify);\n    if (flags', '    if (flags'),
    ('notify-delete-return', '    if (flags & 1) SERVICES->ui_delete(notify);\n    return notify;', '    if (flags & 1) SERVICES->ui_delete(notify);\n    return 0;'),
    ('notify-size', 'SERVICES->allocate(NOTIFY_SIZE);', 'SERVICES->allocate(NOTIFY_SIZE + 4);'),
    ('notify-arguments', 'notify_construct(notify, 0x30, 1);', 'notify_construct(notify, 0x30, 0);'),
    ('notify-vtable', '        PTR(notify, 0) = s_notify_vtable;\n', ''),
    ('notify-close-flags', '    if (notify) ((void *(TC *)(void *, uint32_t))PTR(PTR(notify, 0), 4))(notify, 1);\n    SERVICES->close(object);',
     '    if (notify) ((void *(TC *)(void *, uint32_t))PTR(PTR(notify, 0), 4))(notify, 0);\n    SERVICES->close(object);'),
    ('notify-close-null', '    if (notify) ((void *(TC *)(void *, uint32_t))PTR(PTR(notify, 0), 4))(notify, 1);\n    SERVICES->close(object);',
     '    if (notify && 0) ((void *(TC *)(void *, uint32_t))PTR(PTR(notify, 0), 4))(notify, 1);\n    SERVICES->close(object);'),
    ('notify-close-base', '    SERVICES->close(object);\n}\n\n/* ---- Save video', '}\n\n/* ---- Save video'),
    # Save video's choices
    ('review-word', '    D32(SAVE_DESCRIPTOR(object), 0x10) = 1;\n    D32(SAVE_DESCRIPTOR(object), 0x14) = 0;\n    VCALL(object, 0xec);\n}\nvoid TC fs98_options_save_video_resume',
     '    D32(SAVE_DESCRIPTOR(object), 0x10) = 2;\n    D32(SAVE_DESCRIPTOR(object), 0x14) = 0;\n    VCALL(object, 0xec);\n}\nvoid TC fs98_options_save_video_resume'),
    ('resume-word', '    D32(SAVE_DESCRIPTOR(object), 0xc) = 1;', '    D32(SAVE_DESCRIPTOR(object), 0x10) = 1;'),
    ('resume-close', '    D32(SAVE_DESCRIPTOR(object), 0x14) = 0;\n    VCALL(object, 0xec);\n}\n/* 0x2239d840',
     '    D32(SAVE_DESCRIPTOR(object), 0x14) = 0;\n}\n/* 0x2239d840'),
    ('save-held', 'if (failure != 0 && ((uint32_t (TC *)(void *, uint32_t))vtable[0xdc / 4])(object, failure) != 0)\n        return;\n    D32(SAVE_DESCRIPTOR(object), 8) = 1;',
     'if (failure != 0)\n        return;\n    D32(SAVE_DESCRIPTOR(object), 8) = 1;'),
    ('save-word', '    D32(SAVE_DESCRIPTOR(object), 8) = 1;', '    D32(SAVE_DESCRIPTOR(object), 8) = 2;'),
    ('save-answer', '    D32(SAVE_DESCRIPTOR(object), 0) = 1;\n    ((void (TC *)(void *))vtable[0xec / 4])(object);\n}\n/* 0x2239d8c0',
     '    D32(SAVE_DESCRIPTOR(object), 0) = 2;\n    ((void (TC *)(void *))vtable[0xec / 4])(object);\n}\n/* 0x2239d8c0'),
    ('save-vtable-late', '    ((void (TC *)(void *))vtable[0xec / 4])(object);\n}\n/* 0x2239d8c0', '    VCALL(object, 0xec);\n}\n/* 0x2239d8c0'),
    ('cancel-style', '    D32(object, 0x94) = 1;', '    D32(object, 0x94) = 2;'),
    ('cancel-question', 'AT(object, 0x1440), 0x1011) == 0) return;', 'AT(object, 0x1440), 0x1012) == 0) return;'),
    ('cancel-answer-ignored', 'AT(object, 0x1440), 0x1011) == 0) return;', 'AT(object, 0x1440), 0x1011) == 0) {}'),
    ('cancel-discard', '    descriptor[5] = 1;', '    descriptor[4] = 1;'),
    # Save video's OnInitDialog, fill and the descriptor test
    ('save-init-skin', '    if (!skin(object)) return 0;\n    SERVICES->init_art(AT(object, 0x1358)', '    skin(object);\n    SERVICES->init_art(AT(object, 0x1358)'),
    ('save-init-art', 'init_art(AT(object, 0x1358), 0xf831,', 'init_art(AT(object, 0x1358), 0xf832,'),
    ('save-init-button-order', '    button(object, 0x1804, 0x5a0, 0x132);\n    button(object, 0x1708, 0x5a0, 0x132);',
     '    button(object, 0x1708, 0x5a0, 0x132);\n    button(object, 0x1804, 0x5a0, 0x132);'),
    ('save-init-review-art', '    button(object, 0x1510, 0x680, 0x137);', '    button(object, 0x1510, 0x5a0, 0x137);'),
    ('save-init-description-room', 'D32(SAVE_DESCRIPTOR(object), 0x34) - 1, 0);', 'D32(SAVE_DESCRIPTOR(object), 0x34), 0);'),
    ('save-init-name-room', 'D32(SAVE_DESCRIPTOR(object), 0x20) - 1, 0);', 'D32(SAVE_DESCRIPTOR(object), 0x24) - 1, 0);'),
    ('save-init-label', '    edit(object, 0x1440, 0x11e8);', '    edit(object, 0x1440, 0x12a0);'),
    ('save-init-notify', '    PTR(object, 0x10dc) = fs98_options_new_notify();\n    if (!fs98_options_save_video_has_descriptor', '    fs98_options_new_notify();\n    if (!fs98_options_save_video_has_descriptor'),
    ('save-init-return', '    fs98_options_save_video_fill(object);\n    return 1;\n}', '    fs98_options_save_video_fill(object);\n    return 0;\n}'),
    ('save-fill-text', 'set_window_text(AT(object, 0x14a8), PTR(SAVE_DESCRIPTOR(object), 0x30));', 'set_window_text(AT(object, 0x14a8), PTR(SAVE_DESCRIPTOR(object), 0x1c));'),
    ('save-has-descriptor', '{ return SAVE_DESCRIPTOR(object) != 0; }', '{ return 1; }'),
    # Save video's validate and error
    ('save-validate-room', 'PTR(descriptor, 0x30), (int32_t)D32(descriptor, 0x34));', 'PTR(descriptor, 0x30), (int32_t)D32(descriptor, 0x34) - 1);'),
    ('save-validate-reload', '    descriptor = SAVE_DESCRIPTOR(object);\n    SERVICES->get_window_text(AT(object, 0x1440)', '    SERVICES->get_window_text(AT(object, 0x1440)'),
    ('save-validate-store', '    D32(object, 0x10e0) = result;\n    if (result) return D32(SAVE', '    if (result) return D32(SAVE'),
    ('save-validate-ids', 'D32(SAVE_DESCRIPTOR(object), 0x18) ? 0x11a3 : 0x11a0;', 'D32(SAVE_DESCRIPTOR(object), 0x18) ? 0x11a0 : 0x11a3;'),
    ('save-validate-fill', '    fs98_options_save_video_fill(object);\n    return 0;\n}\n/* 0x2239dc80', '    return 0;\n}\n/* 0x2239dc80'),
    ('error-zero', '    if (code == 0) return 0;\n    if (SERVICES->window_from_handle', '    if (SERVICES->window_from_handle'),
    ('error-review-focus', '== AT(object, 0x1510)) return 0;', '== AT(object, 0x1514)) return 0;'),
    ('error-resume-focus', '== AT(object, 0x160c)) return 0;', '== AT(object, 0x1610)) return 0;'),
    ('error-description', 'AT(object, 0x14a8), D32(SAVE_DESCRIPTOR(object), 0x2c));', 'AT(object, 0x14a8), D32(SAVE_DESCRIPTOR(object), 0x18));'),
    ('error-status', '    if (status != 0x1004) {\n        SERVICES->error_dialog(object, AT(object, 0x1440), status);\n        return focus(object, code);\n    }\n    if (SERVICES->compare_text',
     '    if (status != 0x1005) {\n        SERVICES->error_dialog(object, AT(object, 0x1440), status);\n        return focus(object, code);\n    }\n    if (SERVICES->compare_text'),
    ('error-agreed', 'PTR(descriptor, 0x1c)) == 0) return 0;', 'PTR(descriptor, 0x1c)) != 0) return 0;'),
    ('error-style', '    D32(object, 0x94) = 2;\n    if (SERVICES->error_dialog(object, AT(object, 0x1440), D32(descriptor, 0x18)) == 0) {',
     '    D32(object, 0x94) = 1;\n    if (SERVICES->error_dialog(object, AT(object, 0x1440), D32(descriptor, 0x18)) == 0) {'),
    ('error-refused-clears', '        SERVICES->copy_text((char *)AT(object, 0x10e4), fs98_options_empty_text);\n', ''),
    ('error-refused-focus', '        return focus(object, 0x11a3);', '        return focus(object, code + 1);'),
    ('error-agreed-room', 'AT(object, 0x10e4), 0xff);\n    SERVICES->post_message', 'AT(object, 0x10e4), 0x100);\n    SERVICES->post_message'),
    ('error-agreed-post', 'post_message(D32(object, 0x20), 0x5fa, D32(object, 0x14c8), 0);', 'post_message(D32(object, 0x20), 0x5fa, D32(object, 0x1460), 0);'),
    # Flight video
    ('video-close-forgets', '    PTR(object, 0x10dc) = 0;\n    SERVICES->close(object);', '    SERVICES->close(object);'),
    ('video-cancel-word', '    D32(VIDEO_DESCRIPTOR(object), 0x14) = 0;\n    D32(VIDEO_DESCRIPTOR(object), 0) = 0;', '    D32(VIDEO_DESCRIPTOR(object), 0x14) = 1;\n    D32(VIDEO_DESCRIPTOR(object), 0) = 0;'),
    ('video-accept-answer', '    D32(VIDEO_DESCRIPTOR(object), 0) = 1;', '    D32(VIDEO_DESCRIPTOR(object), 0) = 2;'),
    ('video-accept-held', 'if (failure != 0 && ((uint32_t (TC *)(void *, uint32_t))vtable[0xdc / 4])(object, failure) != 0)\n        return;\n    D32(VIDEO_DESCRIPTOR(object), 0x10) = 0;',
     'if (((uint32_t (TC *)(void *, uint32_t))vtable[0xdc / 4])(object, failure) != 0)\n        return;\n    D32(VIDEO_DESCRIPTOR(object), 0x10) = 0;'),
    ('select-pick', '    uint8_t *item;\n    D32(VIDEO_DESCRIPTOR(object), 0x28) = (uint32_t)',
     '    uint8_t *item;\n    D32(VIDEO_DESCRIPTOR(object), 0x2c) = (uint32_t)'),
    ('select-title', 'set_window_text(AT(object, 0x14a8), (char *)item + 0x100);', 'set_window_text(AT(object, 0x14a8), (char *)item + 0x500);'),
    ('select-writable', 'enable_control(AT(object, 0x11a0), (int32_t)D32(item, 0xa04));', 'enable_control(AT(object, 0x11a0), 1);'),
    ('select-delete', 'enable_control(AT(object, 0x1750), (int32_t)D32(item, 0xa04));', 'enable_control(AT(object, 0x1654), (int32_t)D32(item, 0xa04));'),
    ('populate-record', 'enable_control(AT(object, 0x1558), (int32_t)D32(VIDEO_DESCRIPTOR(object), 0x18));', 'enable_control(AT(object, 0x1558), (int32_t)D32(VIDEO_DESCRIPTOR(object), 0x1c));'),
    ('populate-count-once', '        } while (index < (int32_t)D32(VIDEO_DESCRIPTOR(object), 0x2c));', '        } while (index < count);'),
    ('populate-count-signed', '    if (count > 0) {', '    if ((uint32_t)count > 0) {'),
    ('populate-stride', '            record += RECORD;', '            record += RECORD - 8;'),
    ('populate-item-data', 'LB_SETITEMDATA, entry, fs98_handle(record));', 'LB_SETITEMDATA, index, fs98_handle(record));'),
    ('populate-pick', 'LB_SETCURSEL, D32(VIDEO_DESCRIPTOR(object), 0x28), 0);', 'LB_SETCURSEL, D32(VIDEO_DESCRIPTOR(object), 0x20), 0);'),
    ('populate-rate', 'CB_SETCURSEL, D32(VIDEO_DESCRIPTOR(object), 0x20), 0);', 'CB_SETCURSEL, D32(VIDEO_DESCRIPTOR(object), 0x28), 0);'),
    ('populate-loop', 'set_checked(AT(object, 0x1948), (int32_t)D32(VIDEO_DESCRIPTOR(object), 0x24));', 'set_checked(AT(object, 0x1948), 1);'),
    ('populate-select', '    fs98_options_flight_video_select(object);\n}\n/* 0x2239d4d0', '}\n/* 0x2239d4d0'),
    ('video-init-category', '    D32(object, 0x84) = 0xb;', '    D32(object, 0x84) = 0xa;'),
    ('video-init-combo', 'init_combo(AT(object, 0x1510), AT(object, 0x3e0), AT(object, 0x1258));', 'init_combo(AT(object, 0x1510), AT(object, 0x450), AT(object, 0x1258));'),
    ('video-init-rate', 'send_message(D32(object, 0x1530), CB_SETCURSEL, 0, 0);', 'send_message(D32(object, 0x1530), CB_SETCURSEL, 1, 0);'),
    ('video-init-list', 'init_list(AT(object, 0x13f8), AT(object, 0x450), AT(object, 0x10e8));', 'init_list(AT(object, 0x13f8), AT(object, 0x3e0), AT(object, 0x10e8));'),
    ('video-init-limit', 'send_message(D32(object, 0x1460), EM_LIMITTEXT, 0xff, 0);', 'send_message(D32(object, 0x1460), EM_LIMITTEXT, 0xfe, 0);'),
    ('video-init-check', '        check, AT(object, 0x4c0), 0x139,', '        check, AT(object, 0x4c0), 0x13a,'),
    ('video-init-populate', '    fs98_options_flight_video_populate(object);\n    return 1;', '    return 1;'),
    ('delete-pick', '    D32(VIDEO_DESCRIPTOR(object), 0x28) = (uint32_t)SERVICES->send_message(D32(object, 0x1418), LB_GETCURSEL, 0, 0);\n    descriptor = VIDEO_DESCRIPTOR(object);\n    if',
     '    descriptor = VIDEO_DESCRIPTOR(object);\n    if'),
    ('delete-refused', '(descriptor) != 0) return;', '(descriptor) == 0) return;'),
    ('delete-focus', '    if (!SERVICES->window_enabled(AT(object, 0x1750))) SERVICES->set_focus(AT(object, 0x13f8));', '    SERVICES->set_focus(AT(object, 0x13f8));'),
    ('play-word', '    D32(VIDEO_DESCRIPTOR(object), 0x10) = 1;', '    D32(VIDEO_DESCRIPTOR(object), 0x10) = 2;'),
    ('play-loop', '    D32(VIDEO_DESCRIPTOR(object), 0x24) = D32(object, 0x1a04);\n    descriptor = VIDEO_DESCRIPTOR(object);\n    vtable = PTR(object, 0);\n    descriptor[0] = 0;\n    ((void (TC *)(void *))PTR(vtable, 0xec))(object);\n}\n/* 0x2239d030',
     '    descriptor = VIDEO_DESCRIPTOR(object);\n    vtable = PTR(object, 0);\n    descriptor[0] = 0;\n    ((void (TC *)(void *))PTR(vtable, 0xec))(object);\n}\n/* 0x2239d030'),
    ('record-word', '    D32(VIDEO_DESCRIPTOR(object), 0x14) = 1;', '    D32(VIDEO_DESCRIPTOR(object), 0x14) = 2;'),
    ('record-rate', '    D32(VIDEO_DESCRIPTOR(object), 0x14) = 1;\n    D32(VIDEO_DESCRIPTOR(object), 0x20) = (uint32_t)SERVICES->send_message(D32(object, 0x1530), CB_GETCURSEL, 0, 0);\n',
     '    D32(VIDEO_DESCRIPTOR(object), 0x14) = 1;\n'),
    ('double-click-order', '    fs98_options_flight_video_select(object);\n    fs98_options_flight_video_play(object);', '    fs98_options_flight_video_play(object);\n    fs98_options_flight_video_select(object);'),
    ('rate-field', '    D32(VIDEO_DESCRIPTOR(object), 0x20) = (uint32_t)SERVICES->send_message(D32(object, 0x1530), CB_GETCURSEL, 0, 0);\n}',
     '    D32(VIDEO_DESCRIPTOR(object), 0x24) = (uint32_t)SERVICES->send_message(D32(object, 0x1530), CB_GETCURSEL, 0, 0);\n}'),
    ('validate-readonly', '    if (D32(item, 0xa04) == 0) return 0;', '    if (D32(item, 0xa00) == 0) return 0;'),
    ('validate-loop', '    D32(VIDEO_DESCRIPTOR(object), 0x24) = D32(object, 0x1a04);\n    descriptor = VIDEO_DESCRIPTOR(object);\n    {',
     '    descriptor = VIDEO_DESCRIPTOR(object);\n    {'),
    ('validate-copy-stride', 'PTR(descriptor, 0x30) + D32(descriptor, 0x28) * RECORD;\n        for', 'PTR(descriptor, 0x30) + D32(descriptor, 0x28) * (RECORD - 8);\n        for'),
    ('validate-title-control', '    if (control == 0x11a1) {\n        SERVICES->get_window_text(AT(object, 0x14a8)', '    if (control == 0x11a3) {\n        SERVICES->get_window_text(AT(object, 0x14a8)'),
    ('validate-title-clears', '        record[0] = 0;\n    } else', '    } else'),
    ('validate-name-clears', '        record[0x100] = 0;\n    }', '    }'),
    ('validate-same-name', 'SERVICES->host_strcmpi(s_video->last, name) == 0 || s_video->last[0] == 0)', 'SERVICES->host_strcmpi(s_video->last, name) == 0)'),
    ('validate-same-control', '    if (control == 0x11a3 &&\n', '    if (control != 0x11a1 &&\n'),
    ('validate-same-copies', 'host_strcpy(s_video->last, (const char *)PTR(descriptor, 0x30) + D32(descriptor, 0x28) * RECORD);', 'host_strcpy(s_video->last, name);'),
    ('validate-store', '    D32(object, 0x10e0) = result;\n    if (result == 0) {', '    if (result == 0) {'),
    ('validate-kept', '        SERVICES->host_strcpy(s_video->last, name);\n        fs98_options_flight_video_populate(object);', '        fs98_options_flight_video_populate(object);'),
    ('validate-ids', '    return control == 0x11a1 ? 0x11a1 : 0x11a3;', '    return control == 0x11a1 ? 0x11a3 : 0x11a1;'),
    ('video-error-zero', '    if (code == 0) return 0;\n    status = D32(object, 0x10e0);', '    status = D32(object, 0x10e0);'),
    ('video-error-title', '        SERVICES->error_dialog(object, AT(object, 0x14a8), status);', '        SERVICES->error_dialog(object, AT(object, 0x1440), status);'),
    ('video-error-exists', '    if (status != 0x1004) {\n        SERVICES->error_dialog(object, AT(object, 0x1440), status);\n        return focus(object, code);\n    }\n    D32(object, 0x90)',
     '    if (status != 0x1005) {\n        SERVICES->error_dialog(object, AT(object, 0x1440), status);\n        return focus(object, code);\n    }\n    D32(object, 0x90)'),
    ('video-error-agreed', 'AT(object, 0x1440), status) == 0) return focus(object, code);', 'AT(object, 0x1440), status) != 0) return focus(object, code);'),
    ('video-error-refill', '    fs98_options_flight_video_populate(object);\n    return 0;\n}', '    return 0;\n}'),
]
LOGBOOK = [
    # Add logbook
    ('add-cancel-state', '    D32(object, 0x1404) = 2;', '    D32(object, 0x1404) = 1;'),
    ('add-cancel-answer', '    part[0] = 0;\n    ((void (TC *)(void *))PTR(vtable, 0xec))(object);\n}\n/* 0x2239aa70',
     '    part[0] = 2;\n    ((void (TC *)(void *))PTR(vtable, 0xec))(object);\n}\n/* 0x2239aa70'),
    ('add-read-room', 'PTR(NEW_BOOK(object), 0xc), 0x100);', 'PTR(NEW_BOOK(object), 0xc), (int32_t)D32(NEW_BOOK(object), 0x10));'),
    ('add-check-argument', '    return ((fs98_options_check_fn)PTR(part, 4))(part);\n}\n/* 0x2239aab0', '    return ((fs98_options_check_fn)PTR(part, 4))(object);\n}\n/* 0x2239aab0'),
    ('add-error-exists', '    if (status == 0x1004) return D32(part, 0x1c) == 0;', '    if (status == 0x1004) return D32(part, 0x1c) != 0;'),
    ('add-error-none', '    if (status == 0) return 0;\n    D32(object, 0x8c)', '    D32(object, 0x8c)'),
    ('add-error-store', '    D32(object, 0x8c) = (uint32_t)SERVICES->error_dialog(object, AT(object, 0x1398), status);\n    if (D32(object, 0x8c) == 0) return 0;',
     '    if (SERVICES->error_dialog(object, AT(object, 0x1398), status) == 0) return 0;'),
    ('add-error-focus', '    SERVICES->set_focus(AT(object, 0x1398));\n', ''),
    ('add-error-select', 'post_message(D32(object, 0x13b8), EM_SETSEL, 0, 0xffffffff);', 'post_message(D32(object, 0x13b8), EM_SETSEL, 0, 0);'),
    ('add-accept-state', '    D32(object, 0x1404) = 1;', '    D32(object, 0x1404) = 2;'),
    ('add-accept-read', '    D32(object, 0x1404) = 1;\n    fs98_options_add_logbook_read(object);\n', '    D32(object, 0x1404) = 1;\n'),
    ('add-accept-error-skipped', 'if (fs98_options_add_logbook_check(object) == 0 || fs98_options_add_logbook_error(object) == 0) {',
     'if (fs98_options_add_logbook_check(object) == 0) {'),
    ('add-accept-answer', '        part[0] = 1;', '        part[0] = 2;'),
    ('add-clear-text', 'set_window_text(AT(object, 0x1398), fs98_options_empty_text);', 'set_window_text(AT(object, 0x1398), " ");'),
    ('add-part-offset', '(uint8_t *)PTR(object, 0x10e4) + 0x28;', '(uint8_t *)PTR(object, 0x10e4) + 0x2c;'),
    ('add-init-skin-flags', '    if (!skin(object, 9)) return 0;', '    if (!skin(object, 0xf)) return 0;'),
    ('add-init-button-order', '    button(object, 0x10e8);\n    button(object, 0x11e4);', '    button(object, 0x11e4);\n    button(object, 0x10e8);'),
    ('add-init-notify', '    PTR(object, 0x10dc) = fs98_options_new_notify();\n    if (!fs98_options_add_logbook_has', '    fs98_options_new_notify();\n    if (!fs98_options_add_logbook_has'),
    ('add-init-limit', 'EM_LIMITTEXT, D32(NEW_BOOK(object), 0x10) - 1, 0);', 'EM_LIMITTEXT, D32(NEW_BOOK(object), 0x10), 0);'),
    ('add-init-clear', '    fs98_options_add_logbook_clear(object);\n    return 1;', '    return 1;'),
    # Logbook entry
    ('entry-close', 'void TC fs98_options_logbook_entry_close(void *object) { SERVICES->close(object); }', 'void TC fs98_options_logbook_entry_close(void *object) { (void)object; }'),
    ('entry-cancel-answer', '    part[0] = 0;\n    ((void (TC *)(void *))PTR(vtable, 0xec))(object);\n}\n/* 0x22399d00', '    part[0] = 1;\n    ((void (TC *)(void *))PTR(vtable, 0xec))(object);\n}\n/* 0x22399d00'),
    ('entry-accept-answer', '    D32(ENTRY(object), 0) = 1;', '    D32(ENTRY(object), 0) = 2;'),
    ('entry-part-offset', '(uint8_t *)PTR(object, 0x10e0) + 0x54;', '(uint8_t *)PTR(object, 0x10e0) + 0x50;'),
    ('fill-totals-label', 'SERVICES->set_sims_text(AT(object, 0x10ec),', 'SERVICES->set_sims_text(AT(object, 0x11a4),'),
    ('fill-totals-stride', '(const char *)PTR(part, 0x98) + D32(part, 0xa0) * RECORD);', '(const char *)PTR(part, 0x98) + D32(part, 0xa0) * (RECORD - 8));'),
    ('fill-count-once', '            } while (index < D32(part, 0x9c));', '            } while (index < 3);'),
    ('fill-reload', '                part = ENTRY(object);\n                ++index;', '                ++index;'),
    ('fill-stride', '                offset += RECORD;', '                offset += RECORD - 8;'),
    ('fill-empty', '        if (D32(part, 0x9c) != 0) {', '        if (1) {'),
    ('fill-pick', 'CB_SETCURSEL, D32(ENTRY(object), 0xa0), 0);', 'CB_SETCURSEL, D32(ENTRY(object), 0x9c), 0);'),
    ('fill-field', 'set_window_text(AT(object, 0x1be0), PTR(ENTRY(object), 0x48));', 'set_window_text(AT(object, 0x1be0), PTR(ENTRY(object), 0x5c));'),
    ('init-category', '    D32(object, 0x84) = 0xb;', '    D32(object, 0x84) = 0xc;'),
    ('init-totals-hides', '        SERVICES->show_window(AT(object, 0x15f4), 0);\n', ''),
    ('init-totals-title', 'load_string_a(D32(object, 0x80), 0xf744,', 'load_string_a(D32(object, 0x80), 0xf74f,'),
    ('init-entry-combo', 'init_combo(AT(object, 0x1c48), AT(object, 0x3e0), AT(object, 0x15f4));', 'init_combo(AT(object, 0x1c48), AT(object, 0x3e0), AT(object, 0x1760));'),
    ('init-title-room', 'title, 0x27);\n    } else', 'title, 0x28);\n    } else'),
    ('init-title-text', 'SERVICES->set_window_text(AT(object, 0x1454), title);', 'SERVICES->set_window_text(AT(object, 0x1454), "");'),
    ('init-group', 'init_group(AT(object, 0x16ac), AT(object, 0x220));', 'init_group(AT(object, 0x16ac), AT(object, 0x370));'),
    ('init-day-flags', '    edit(object, 0x1be0, 0x1988, 5);', '    edit(object, 0x1be0, 0x1988, 4);'),
    ('init-date-flags', '    edit(object, 0x1aa8, 0x153c, 0x80);', '    edit(object, 0x1aa8, 0x153c, 0);'),
    ('init-time-room', 'EM_LIMITTEXT, D32(ENTRY(object), 0x60) - 3, 0);', 'EM_LIMITTEXT, D32(ENTRY(object), 0x60) - 1, 0);'),
    ('init-fill', '    fs98_options_logbook_entry_fill(object);\n    if (D32(ENTRY(object), 0xa4)) {', '    if (D32(ENTRY(object), 0xa4)) {'),
    ('init-totals-disable', '        SERVICES->enable_control(AT(object, 0x1b10), 0);\n', ''),
    ('init-totals-focus', '        SERVICES->set_focus(AT(object, 0x1a40));\n', ''),
    ('validate-totals', '        SERVICES->get_window_text(AT(object, 0x1a40), PTR(part, 0x34), (int32_t)D32(part, 0x38));\n        return 0;',
     '        SERVICES->get_window_text(AT(object, 0x1a40), PTR(part, 0x34), (int32_t)D32(part, 0x38));\n        return 1;'),
    ('validate-reload', '    part = ENTRY(object);\n    SERVICES->get_window_text(AT(object, 0x1be0)', '    SERVICES->get_window_text(AT(object, 0x1be0)'),
    ('validate-pick', 'D32(ENTRY(object), 0xa0) = (uint32_t)SERVICES->send_message(D32(object, 0x1c68), CB_GETCURSEL, 0, 0);', '(void)0;'),
    ('validate-cut', '    name[0x10] = 0;', '    name[0x11] = 0;'),
    ('validate-name-at', '    out = PTR(ENTRY(object), 0x20);', '    out = PTR(ENTRY(object), 0x34);'),
    ('validate-order', '    if (D32(part, 0x30)) return 0x1198;\n    if (D32(part, 0x44)) return 0x1194;', '    if (D32(part, 0x44)) return 0x1194;\n    if (D32(part, 0x30)) return 0x1198;'),
    ('validate-answer', '    if (D32(part, 0x6c)) return 0x1195;\n    return result;', '    if (D32(part, 0x6c)) return 0x1195;\n    return 0;'),
    ('validate-reload-after-check', '    result = ((fs98_options_check_fn)PTR(part, 4))(part);\n    part = ENTRY(object);', '    result = ((fs98_options_check_fn)PTR(part, 4))(part);'),
    ('error-zero', '    if (code == 0) {\n        entry_error_cleanup', '    if (code == 1) {\n        entry_error_cleanup'),
    ('error-date-accepted', 'AT(object, 0x1aa8), D32(part, 8))) target = 0x1199;', 'AT(object, 0x1aa8), D32(part, 8))) target = 0x1198;'),
    ('error-day-value', 'fs98_handle(part + 0x44))) target = 0x1194;', 'D32(part, 0x44))) target = 0x1194;'),
    ('error-night-value', 'fs98_handle(part + 0x58))) target = 0x1196;', 'D32(part, 0x58))) target = 0x1196;'),
    ('error-total', '    } else if (D32(part, 0x6c) == 0x1013) {', '    } else if (D32(part, 0x6c) == 0x1014) {'),
    ('error-total-shows', '        SERVICES->set_sims_text(AT(object, 0x18d0), first.text);\n', ''),
    ('error-total-restores', '        SERVICES->set_sims_text(AT(object, 0x18d0), second.text);\n', ''),
    ('error-total-swapped', '        SERVICES->get_sims_text(AT(object, 0x18d0), &second);\n        SERVICES->window_text_string(AT(object, 0x1b78), &first);',
     '        SERVICES->get_sims_text(AT(object, 0x18d0), &first);\n        SERVICES->window_text_string(AT(object, 0x1b78), &second);'),
    ('error-instrument-value', 'fs98_handle(part + 0x6c))) target = 0x1195;', 'D32(part, 0x6c))) target = 0x1195;'),
    ('error-destroy-order', "    if (state->live > 1) { state->live = 1; SERVICES->string_destroy(state->second); }\n    if (state->live > 0) { state->live = 0; SERVICES->string_destroy(state->first); }",
     "    if (state->live > 1) { state->live = 1; SERVICES->string_destroy(state->first); }\n    if (state->live > 0) { state->live = 0; SERVICES->string_destroy(state->second); }"),
]
BOOK = [
    ('scroll-nothing', '{ (void)object; (void)a; (void)b; (void)c; }', '{ (void)object; (void)a; (void)b; SERVICES->ui_delete(object); (void)c; }'),
    ('list-delete-flag', '    if (flags & 1) SERVICES->ui_delete(list);', '    if (flags & 2) SERVICES->ui_delete(list);'),
    ('list-delete-destroy', '    SERVICES->list_destroy(list);\n', ''),
    ('close-notify-at', '    void *notify = PTR(object, 0x10f8);', '    void *notify = PTR(object, 0x10dc);'),
    ('cancel-state', '    D32(object, 0x1af4) = 2;', '    D32(object, 0x1af4) = 1;'),
    ('read-books', '    D32(BLOCK(object), 0x20) = (uint32_t)selection(BOOKS(object));\n    D32(BLOCK(object), 0x4c)', '    D32(BLOCK(object), 0x24) = (uint32_t)selection(BOOKS(object));\n    D32(BLOCK(object), 0x4c)'),
    ('read-rows', '    D32(BLOCK(object), 0x4c) = (uint32_t)selection(ROWS(object));\n}', '    D32(BLOCK(object), 0x4c) = (uint32_t)selection(BOOKS(object));\n}'),
    ('accept-state', '    D32(object, 0x1af4) = 1;', '    D32(object, 0x1af4) = 3;'),
    ('accept-read', '    D32(object, 0x1af4) = 1;\n    fs98_options_book_read(object);', '    D32(object, 0x1af4) = 1;'),
    ('accept-answer', '        block[0] = 1;', '        block[0] = 2;'),
    ('fill-stride', '++index, book += BOOK)', '++index, book += BOOK - 4)'),
    ('fill-count', 'index < D32(BLOCK(object), 0x1c);', 'index <= D32(BLOCK(object), 0x1c);'),
    ('fill-data', 'LB_SETITEMDATA, entry, fs98_handle(book));', 'LB_SETITEMDATA, index, fs98_handle(book));'),
    ('fill-kept', '    D32(object, 0x10dc) = D32(BLOCK(object), 0x20);', '    D32(object, 0x10dc) = D32(BLOCK(object), 0x1c);'),
    ('show-none', '    if (chosen == -1) {\n        show_cleanup', '    if (chosen == -2) {\n        show_cleanup'),
    ('show-title', 'SERVICES->set_window_text(AT(object, 0x1554), line.text);', 'SERVICES->set_window_text(AT(object, 0x1554), "");'),
    ('show-choose', '    call(object, 3, D32(BLOCK(object), 0x20));\n    row', '    row'),
    ('show-rows-early', '    row = PTR(BLOCK(object), 0x50);\n    SERVICES->enable_control(AT(object, 0x150c), 1);', '    SERVICES->enable_control(AT(object, 0x150c), 1);\n    row = PTR(BLOCK(object), 0x50);'),
    ('show-aircraft', '"%-16s", (const char *)remarks - 0x11);', '"%-16s", (const char *)remarks - 0x10);'),
    ('show-remarks-width', '"%-24s", (const char *)remarks);', '"%-23s", (const char *)remarks);'),
    ('show-short-tab', 'if (SERVICES->text_length((const char *)remarks) < 3)', 'if (SERVICES->text_length((const char *)remarks) < 2)'),
    ('show-time', '"%6s", (const char *)remarks + 0x27);', '"%6s", (const char *)remarks + 0x20);'),
    ('show-row-data', 'LB_SETITEMDATA, entry, fs98_handle(row));', 'LB_SETITEMDATA, entry, fs98_handle(line.text));'),
    ('show-row-stride', '            row += ROW;', '            row += ROW + 1;'),
    ('show-count-once', '        } while (index < D32(BLOCK(object), 0x48));', '        } while (index < 2);'),
    ('show-empty', '    if (D32(BLOCK(object), 0x48) < 1) {', '    if (D32(BLOCK(object), 0x48) < 2) {'),
    ('show-empty-rows', '        SERVICES->enable_control(AT(object, 0x150c), 0);\n', ''),
    ('show-totals-string', 'load_string_a(D32(object, 0x80), 0xf759, buffer, 0x18);', 'load_string_a(D32(object, 0x80), 0xf75a, buffer, 0x18);'),
    ('show-totals-field', 'column(&line, "%6s", PTR(BLOCK(object), 0x128));', 'column(&line, "%6s", PTR(BLOCK(object), 0x13c));'),
    ('show-first-row', '        D32(BLOCK(object), 0x4c) = 0;\n', ''),
    ('show-choose-row', '        call(object, 7, 0);', '        call(object, 7, 1);'),
    ('show-deletable', 'D32(book, 0x120) ? 1 : 0);', 'D32(book, 0x11c) ? 1 : 0);'),
    ('refresh-none', '    if (D32(BLOCK(object), 0x1c) != 0) {\n        SERVICES->enable_control(AT(object, 0x19f4), 1);', '    if (D32(BLOCK(object), 0x1c) > 1) {\n        SERVICES->enable_control(AT(object, 0x19f4), 1);'),
    ('refresh-show', '        fs98_options_book_fill_books(object);\n        fs98_options_book_show_book(object);', '        fs98_options_book_fill_books(object);'),
    ('refresh-clear', '    SERVICES->set_window_text(AT(object, 0x1554), fs98_options_empty_text);\n    SERVICES->send_message(BOOKS', '    SERVICES->send_message(BOOKS'),
    ('open-field', '{9, 0x74}', '{9, 0x60}'),
    ('new-row-mode', '    D32(BLOCK(object), 0xe8) = 4;', '    D32(BLOCK(object), 0xe8) = 5;'),
    ('new-row-template', '    if (D32(BLOCK(object), 0x48) != 0) open_row(object, 0);', '    open_row(object, 0);'),
    ('new-row-op', '    call(object, 4, (uint32_t)chosen);', '    call(object, 4, D32(BLOCK(object), 0x20) + 1);'),
    ('new-row-focus', '    SERVICES->set_focus(AT(object, 0x19f4));', '    SERVICES->set_focus(AT(object, 0x18f8));'),
    ('edit-row-none', '    if (row == -1) return;\n    D32(BLOCK(object), 0x4c) = (uint32_t)row;\n    call(object, 7, (uint32_t)row);', '    D32(BLOCK(object), 0x4c) = (uint32_t)row;\n    call(object, 7, (uint32_t)row);'),
    ('edit-row-mode', '    D32(BLOCK(object), 0xe8) = 5;', '    D32(BLOCK(object), 0xe8) = 4;'),
    ('edit-row-offset', '    open_row(object, (uint32_t)row * ROW);', '    open_row(object, (uint32_t)row * ROW + 1);'),
    ('delete-row-op', '    call(object, 6, D32(BLOCK(object), 0x4c));', '    call(object, 6, (uint32_t)row + 1);'),
    ('new-book-op', '    call(object, 1, D32(BLOCK(object), 0x20));', '    call(object, 1, 0);'),
    ('delete-book-focus', '    if (SERVICES->window_enabled(AT(object, 0x17fc)) == 0)', '    if (SERVICES->window_enabled(AT(object, 0x17fc)) != 0)'),
    ('delete-book-post', 'post_message(D32(object, 0x20), 0x5fa, D32(object, 0x1720), 0);', 'post_message(D32(object, 0x20), 0x5fa, D32(object, 0x1720), 1);'),
    ('choose-row-op', '    call(object, 7, D32(BLOCK(object), 0x4c));\n}\n/* 0x22399600', '    call(object, 7, 0);\n}\n/* 0x22399600'),
    ('rename-room', 'title, 0x1f);', 'title, 0x20);'),
    ('rename-same', 'if (SERVICES->compare_text(title, book) == 0) return;', 'if (SERVICES->compare_text(title, book) != 0) return;'),
    ('rename-op', 'if (call(object, 8, (uint32_t)chosen) != 0 && D32(BLOCK(object), 8) != 0) {', 'if (call(object, 8, (uint32_t)chosen) == 0 && D32(BLOCK(object), 8) != 0) {'),
    ('rename-status', 'if (call(object, 8, (uint32_t)chosen) != 0 && D32(BLOCK(object), 8) != 0) {', 'if (call(object, 8, (uint32_t)chosen) != 0) {'),
    ('rename-select', 'post_message(D32(object, 0x1574), EM_SETSEL, 0, 0xffffffff);', 'post_message(D32(object, 0x1574), EM_SETSEL, 0, 0);'),
    ('rename-refill', '    fs98_options_book_fill_books(object);\n}\n/* 0x22398550', '}\n/* 0x22398550'),
    ('init-stops', '    D32(object, 0x10e8) = 0x125;', '    D32(object, 0x10e8) = 0x126;'),
    ('init-total-guard', '    if (!(s_state->guard & 1)) {\n        s_state->guard |= 1;', '    if (!(s_state->guard & 2)) {\n        s_state->guard |= 1;'),
    ('init-total-base', 'font_construct(font, SERVICES->base_font(1));', 'font_construct(font, SERVICES->base_font(3));'),
    ('init-total-exit', 'register_exit(fs98_options_book_total_font_destroy);', 'register_exit(fs98_options_book_rows_font_destroy);'),
    ('init-total-field', '    D32(font, 0xc) = D32(object, 0x37c);', '    D32(font, 0xc) = D32(object, 0x378);'),
    ('init-total-stops', 'set_tab_stops(font, 4, (int32_t *)AT(object, 0x10e8));', 'set_tab_stops(font, 4, (int32_t *)AT(object, 0x10e0));'),
    ('init-rows-field', '    D32(font, 0x24) = D32(object, 0x474);', '    D32(font, 0x24) = D32(object, 0x470);'),
    ('init-rows-stops', 'set_tab_stops(font, 6, (int32_t *)AT(object, 0x10e0));', 'set_tab_stops(font, 5, (int32_t *)AT(object, 0x10e0));'),
    ('init-books-list', 'init_list(AT(object, 0x15bc), AT(object, 0x3e0), 0);', 'init_list(AT(object, 0x15bc), AT(object, 0x3e0), AT(object, 0x12e4));'),
    ('init-totals-font', 'init_text(AT(object, 0x1454), s_state->total_font);', 'init_text(AT(object, 0x1454), s_state->rows_font);'),
    ('init-rows-list', 'init_list(AT(object, 0x150c), s_state->rows_font, AT(object, 0x139c));', 'init_list(AT(object, 0x150c), s_state->total_font, AT(object, 0x139c));'),
    ('init-measure-final', '        D32(object, 0x1af8) = 0x299;', '        (void)0;'),
    ('init-label-room', 'AT(object, 0x1b00), 0xff);', 'AT(object, 0x1b00), 0xfe);'),
    ('init-label-measure', '        D32(object, 0x1afc) = (uint32_t)(length * 10 / 5);', '        D32(object, 0x1afc) = (uint32_t)(length * 10 / 4);'),
    ('init-notify', '    PTR(object, 0x10f8) = fs98_options_new_notify();', '    fs98_options_new_notify();'),
    ('init-limit', 'EM_LIMITTEXT, D32(BLOCK(object), 0x10) - 1, 0);', 'EM_LIMITTEXT, D32(BLOCK(object), 0x10), 0);'),
    ('init-refresh', '    fs98_options_book_refresh(object);\n    return 1;\n}', '    return 1;\n}'),
]
GRAPHS = [
    ('block-debug-fill', 'block != (void *)(uintptr_t)0xcdcdcdcd) return 1;', 'block != (void *)(uintptr_t)0xcdcdcdce) return 1;'),
    ('block-message', 'SERVICES->message_box(s_bad_block, 0, 0);', 'SERVICES->message_box(s_bad_block, 0x10, 0);'),
    ('fit-window', '    D32(object, 0x10dc) = D32(graph, 0x20);', '    D32(object, 0x10dc) = D32(graph, 0x24);'),
    ('fit-size', 'rect.right - rect.left, rect.bottom - rect.top, 1);', 'rect.right - rect.left, rect.bottom - rect.top, 0);'),
    ('fit-height', 'rect.right - rect.left, rect.bottom - rect.top, 1);', 'rect.right - rect.left, rect.bottom, 1);'),
    ('landing-draw-state', '    D32(object, 0x10e8) = 1;\n    window = D32(object, 0x10dc);', '    D32(object, 0x10e8) = 2;\n    window = D32(object, 0x10dc);'),
    ('landing-draw-return', '    control(block, 1, window);\n    return 0;\n}\n/* 0x22397ba0', '    control(block, 1, window);\n    return 1;\n}\n/* 0x22397ba0'),
    ('landing-accept-state', '    D32(object, 0x1720) = 1;', '    D32(object, 0x1720) = 2;'),
    ('landing-accept-answer', '    D32(LANDING(object), 0) = 1;', '    D32(LANDING(object), 0) = 0;'),
    ('landing-cancel-op', '        D32(object, 0x10e8) = 2;\n        control(block, 2, window);\n    }\n    ((void (TC *)(void *))PTR(PTR(object, 0), 0xec))(object);\n}\n/* 0x22398010',
     '        D32(object, 0x10e8) = 2;\n        control(block, 1, window);\n    }\n    ((void (TC *)(void *))PTR(PTR(object, 0), 0xec))(object);\n}\n/* 0x22398010'),
    ('landing-set-up-op', '    D32(object, 0x10e8) = 0;\n    control(block, 0, D32(object, 0x10dc));', '    D32(object, 0x10e8) = 0;\n    control(block, 3, D32(object, 0x10dc));'),
    ('landing-init-text', '    SERVICES->init_text(AT(object, 0x13cc), AT(object, 0x220));', '    SERVICES->init_text(AT(object, 0x13cc), AT(object, 0x370));'),
    ('landing-init-graph', '    fit_graph(object, 0x11a8);', '    fit_graph(object, 0x11af);'),
    ('landing-init-set-up', '    fit_graph(object, 0x11a8);\n    fs98_options_landing_set_up(object);', '    fit_graph(object, 0x11a8);'),
    ('scale-format', 'SERVICES->format_int(high, "%4d",', 'SERVICES->format_int(high, "%5d",'),
    ('scale-ends', 'SERVICES->to_int(PTR(LANDING(object), 0x18)));', 'SERVICES->to_int(PTR(LANDING(object), 0x14)));'),
    ('scale-first', '    if (D32(object, 0x10e0) != 0) {', '    if (D32(object, 0x10e0) == 0) {'),
    ('scale-first-cleared', '        D32(object, 0x10e0) = 0;\n', ''),
    ('scale-caption', 'SERVICES->string_assign(&caption, PTR(block, 0x1c));', 'SERVICES->string_assign(&caption, PTR(block, 0x10));'),
    ('scale-caption-gap', 'SERVICES->string_append(&caption, "  ");', 'SERVICES->string_append(&caption, " ");'),
    ('scale-caption-string', 'SERVICES->load_string_a(D32(object, 0x80), 0xf750, buffer, 0x100);', 'SERVICES->load_string_a(D32(object, 0x80), 0xf751, buffer, 0x100);'),
    ('scale-release', '        SERVICES->release_buffer(&unused, -1);', '        SERVICES->release_buffer(&unused, 0x100);'),
    ('scale-touchdown', 'SERVICES->set_sims_text(AT(object, 0x1484), PTR(LANDING(object), 0x10));', 'SERVICES->set_sims_text(AT(object, 0x1484), PTR(LANDING(object), 0x1c));'),
    ('scale-graph', '    graph = SERVICES->dialog_item(object, 0x11a8);', '    graph = SERVICES->dialog_item(object, 0x11af);'),
    ('scale-corner', '    SERVICES->screen_to_client(D32(object, 0x20), &rect.right);\n', ''),
    ('scale-step', '    step = (rect.bottom - rect.top) / 16;', '    step = (rect.bottom - rect.top) / 15;'),
    ('scale-step-signed', '    step = (rect.bottom - rect.top) / 16;', '    step = (int32_t)((uint32_t)(rect.bottom - rect.top) / 16);'),
    ('scale-high', '    y = rect.bottom - step * 7 - 2;', '    y = rect.bottom - step * 7;'),
    ('scale-mode', '    SERVICES->dc_mode(dc, 1);', '    SERVICES->dc_mode(dc, 2);'),
    ('scale-color', 'vtable[0x38 / 4])(dc, 0xffffff);', 'vtable[0x38 / 4])(dc, 0xfffffe);'),
    ('scale-align', '    SERVICES->dc_align(dc, 2);', '    SERVICES->dc_align(dc, 0);'),
    ('scale-x', '        text_out(dc, rect.left - 0x10, y, high,', '        text_out(dc, rect.left - 0xf, y, high,'),
    ('scale-low', '        y -= step * 5 + 2;', '        y -= step * 5;'),
    ('scale-zero', 'rect.bottom - (step * 2 + 2), "0", 1);', 'rect.bottom - step * 2, "0", 1);'),
    ('paint-none', '    if (D32(LANDING(object), 0xc) != 0) {', '    if (D32(LANDING(object), 0x10) != 0) {'),
    ('paint-scale', '        fs98_options_landing_scale(object, dc);\n', ''),
    ('paint-op', '        D32(object, 0x10e8) = 1;\n        control(block, 1, window);\n    }\n    paint_cleanup', '        D32(object, 0x10e8) = 1;\n        control(block, 0, window);\n    }\n    paint_cleanup'),
    ('manoeuvre-draw-op', '        D32(object, 0x10e4) = 1;\n        control(block, 1, window);', '        D32(object, 0x10e4) = 1;\n        control(block, 0, window);'),
    ('manoeuvre-label-once', '    if (D32(object, 0x1440) == 0 && D32(MANOEUVRE(object), 0x10) != 0) {', '    if (D32(MANOEUVRE(object), 0x10) != 0) {'),
    ('manoeuvre-label-scale', '    if (D32(object, 0x1440) == 0 && D32(MANOEUVRE(object), 0x10) != 0) {', '    if (D32(object, 0x1440) == 0) {'),
    ('manoeuvre-label-made', '        D32(object, 0x1440) = 1;\n', ''),
    ('manoeuvre-label-text', 'SERVICES->string_assign(&label, PTR(MANOEUVRE(object), 0x14));', 'SERVICES->string_assign(&label, PTR(MANOEUVRE(object), 0x10));'),
    ('manoeuvre-label-string', 'D32(MANOEUVRE(object), 0xc) != 0 ? 0xf751 : 0xf750;', 'D32(MANOEUVRE(object), 0xc) != 0 ? 0xf750 : 0xf751;'),
    ('manoeuvre-label-room', 'buffer = SERVICES->get_buffer(&caption, 0x100);', 'buffer = SERVICES->get_buffer(&caption, 0xff);'),
    ('manoeuvre-label-set', 'SERVICES->set_sims_text(AT(object, 0x12cc), label.text);', 'SERVICES->set_sims_text(AT(object, 0x1384), label.text);'),
    ('manoeuvre-draw-return', '    fs98_options_unwind_leave(&state.frame);\n    return 0;\n}\n/* 0x2239ae90', '    fs98_options_unwind_leave(&state.frame);\n    return 1;\n}\n/* 0x2239ae90'),
    ('manoeuvre-accept-state', '    D32(object, 0x143c) = 1;', '    D32(object, 0x143c) = 2;'),
    ('manoeuvre-cancel-answer', '    D32(MANOEUVRE(object), 0) = 0;', '    D32(MANOEUVRE(object), 0) = 1;'),
    ('manoeuvre-set-up-state', '    D32(object, 0x10e4) = 0;\n    control(block, 0, D32(object, 0x10dc));', '    D32(object, 0x10e4) = 1;\n    control(block, 0, D32(object, 0x10dc));'),
    ('manoeuvre-init-order', '    ok_button(object, 0x11d0);\n    SERVICES->init_art(AT(object, 0x10e8)', '    SERVICES->init_art(AT(object, 0x10e8), 0xf831, AT(object, 0xff4), AT(object, 0x7e8), 2);\n    ok_button(object, 0x11d0);\n    (void)(AT(object, 0x10e8)'),
    ('manoeuvre-init-graph', '    fit_graph(object, 0x11af);', '    fit_graph(object, 0x11a8);'),
]
ANALYSIS = [
    ('on-index', 'GWL_USERDATA_);\n    return', '-20);\n    return'),
    ('on-reread', '    return D32(object, window) == (uint32_t)data;', '    return 1 == (uint32_t)data;'),
    ('dependents-count', 'for (index = 0; index < 6; ++index) SERVICES->enable_control', 'for (index = 0; index < 5; ++index) SERVICES->enable_control'),
    ('dependents-order', '{0x176c, 0x15b0, 0x1338, 0x1380, 0x11c8, 0x1280}', '{0x15b0, 0x176c, 0x1338, 0x1380, 0x11c8, 0x1280}'),
    ('check-bitmap-arg', '        check, AT(object, 0x4c0), bitmap,', '        check, AT(object, 0x4c0), bitmap + 1,'),
    ('has-value', '{ return BLOCK(object) != 0; }', '{ return 1; }'),
    ('nothing-does', 'void TC fs98_options_analysis_nothing(void *object) { (void)object; }', 'void TC fs98_options_analysis_nothing(void *object) { dependents(object, 1); }'),
    ('off-window', 'if (on(object, 0x1854)) dependents(object, 0); }', 'if (on(object, 0x14dc)) dependents(object, 0); }'),
    ('first-enables', 'if (on(object, 0x14dc)) dependents(object, 0); }', 'if (on(object, 0x14dc)) dependents(object, 1); }'),
    ('second-window', 'if (on(object, 0x13e8)) dependents(object, 0); }', 'if (on(object, 0x1698)) dependents(object, 0); }'),
    ('third-disables', 'if (on(object, 0x1698)) dependents(object, 1); }', 'if (on(object, 0x1698)) dependents(object, 0); }'),
    ('cancel-state', '    D32(object, 0x1b20) = 2;', '    D32(object, 0x1b20) = 1;'),
    ('read-on', '    D32(BLOCK(object), 0xc) = off == 0;', '    D32(BLOCK(object), 0xc) = off;'),
    ('read-none', '    D32(BLOCK(object), 0x14) = 0xffffffff;', '    D32(BLOCK(object), 0x14) = 0;'),
    ('read-order', '    if (on(object, 0x14dc)) D32(BLOCK(object), 0x14) = 0;\n    else if (on(object, 0x13e8)) D32(BLOCK(object), 0x14) = 1;',
     '    if (on(object, 0x13e8)) D32(BLOCK(object), 0x14) = 1;\n    else if (on(object, 0x14dc)) D32(BLOCK(object), 0x14) = 0;'),
    ('read-third-flag', '    D32(BLOCK(object), 0x24) = (uint32_t)on(object, 0x1698);', '    D32(BLOCK(object), 0x24) = (uint32_t)on(object, 0x13e8);'),
    ('read-box', '    D32(BLOCK(object), 0x2c) = D32(object, 0x166c);', '    D32(BLOCK(object), 0x2c) = D32(object, 0x1828);'),
    ('read-combo', 'D32(BLOCK(object), 0x3c) = (uint32_t)SERVICES->send_message(D32(object, 0x13a0)', 'D32(BLOCK(object), 0x38) = (uint32_t)SERVICES->send_message(D32(object, 0x13a0)'),
    ('populate-off', 'set_radio(AT(object, 0x1834), D32(BLOCK(object), 0xc) == 0);', 'set_radio(AT(object, 0x1834), D32(BLOCK(object), 0xc) != 0);'),
    ('populate-modes', '    if (D32(BLOCK(object), 0xc) != 0) {\n        switch', '    if (1) {\n        switch'),
    ('populate-mode', '        case 1: SERVICES->set_radio(AT(object, 0x13c8), 1); break;', '        case 1: SERVICES->set_radio(AT(object, 0x1678), 1); break;'),
    ('populate-box', 'set_checked(AT(object, 0x176c), (int32_t)D32(BLOCK(object), 0x1c));', 'set_checked(AT(object, 0x176c), (int32_t)D32(BLOCK(object), 0x2c));'),
    ('populate-combo', 'CB_SETCURSEL, D32(BLOCK(object), 0x34), 0);', 'CB_SETCURSEL, D32(BLOCK(object), 0x3c), 0);'),
    ('populate-third', '    if (!on(object, 0x1698)) dependents(object, 0);', '    if (on(object, 0x1698)) dependents(object, 0);'),
    ('report-store', '    D32(object, 0x8c) = (uint32_t)SERVICES->error_dialog(object, control ? AT(object, control) : 0, status);\n    if (D32(object, 0x8c) == 0) return 0;',
     '    if (SERVICES->error_dialog(object, control ? AT(object, control) : 0, status) == 0) return 0;'),
    ('report-control', 'error_dialog(object, control ? AT(object, control) : 0, status);', 'error_dialog(object, AT(object, control ? control : 0x1834), status);'),
    ('report-focus', 'SERVICES->set_focus(AT(object, control ? control : 0x1834));', 'SERVICES->set_focus(AT(object, control ? control : 0x14bc));'),
    ('report-select', 'post_message(D32(object, window), EM_SETSEL, 0, 0xffffffff);', 'post_message(D32(object, window), EM_SETSEL, 0, 0);'),
    ('error-fields', '{0x18, 0x176c, 0x178c}, {0x28, 0x15b0, 0x15d0}', '{0x28, 0x15b0, 0x15d0}, {0x18, 0x176c, 0x178c}'),
    ('error-last', '{0x38, 0x1380, 0x13a0}', '{0x38, 0x1338, 0x13a0}'),
    ('error-count', '    for (index = 0; index < 6; ++index) {\n        uint32_t status', '    for (index = 0; index < 5; ++index) {\n        uint32_t status'),
    ('error-answer', 'status, fields[index][2])) return D32(object, 0x8c);', 'status, fields[index][2])) return 1;'),
    ('accept-state', '    D32(object, 0x1b20) = 1;', '    D32(object, 0x1b20) = 2;'),
    ('accept-read', '    D32(object, 0x1b20) = 1;\n    fs98_options_analysis_read(object);', '    D32(object, 0x1b20) = 1;'),
    ('accept-error', 'if (fs98_options_check(object) == 0 || fs98_options_analysis_error(object) == 0) {', 'if (fs98_options_check(object) == 0) {'),
    ('init-category', '    D32(object, 0x84) = 0xb;', '    D32(object, 0x84) = 0xa;'),
    ('init-combo-label', 'init_combo(AT(object, 0x1380), AT(object, 0x3e0), AT(object, 0x1280));', 'init_combo(AT(object, 0x1380), AT(object, 0x3e0), AT(object, 0x11c8));'),
    ('init-check-bitmap', '    check_init(object, 0x15b0, 0x139);', '    check_init(object, 0x15b0, 0x134);'),
    ('init-populate', '    fs98_options_analysis_populate(object);\n    state.title', '    state.title'),
    ('init-title', 'SERVICES->set_window_text(object, title.text);', 'SERVICES->set_window_text(AT(object, 0x10e0), title.text);'),
]
REPLAY = [
    ('cancel-answer', '    block[0] = 0;\n    ((void (TC *)(void *))PTR(vtable, 0xec))(object);', '    block[0] = 1;\n    ((void (TC *)(void *))PTR(vtable, 0xec))(object);'),
    ('accept-held', 'if (failure != 0 && ((uint32_t (TC *)(void *, uint32_t))vtable[0xdc / 4])(object, failure) != 0)', 'if (failure != 0)'),
    ('accept-answer', '    D32(BLOCK(object), 0) = 1;', '    D32(BLOCK(object), 0) = 2;'),
    ('has-value', '{ return BLOCK(object) != 0; }', '{ return 1; }'),
    ('populate-radix', 'SERVICES->long_to_text((int32_t)D32(BLOCK(object), 0x30), text, 10);', 'SERVICES->long_to_text((int32_t)D32(BLOCK(object), 0x30), text, 16);'),
    ('populate-length', 'SERVICES->long_to_text((int32_t)D32(BLOCK(object), 0x14), text, 10);', 'SERVICES->long_to_text((int32_t)D32(BLOCK(object), 0xc), text, 10);'),
    ('populate-loop', 'set_checked(AT(object, 0x1774), (int32_t)D32(BLOCK(object), 0x4c));', 'set_checked(AT(object, 0x1774), 1);'),
    ('populate-speed-pos', 'UDM_SETPOS_, 0, D32(BLOCK(object), 0x30) & 0xffff);', 'UDM_SETPOS_, 0, D32(BLOCK(object), 0x30));'),
    ('populate-range', '(D32(BLOCK(object), 0xc) & 0xffff) | 0x10000);', '(D32(BLOCK(object), 0xc) & 0xffff) | 0x20000);'),
    ('populate-length-pos', 'UDM_SETPOS_, 0, D32(BLOCK(object), 0x14) & 0xffff);', 'UDM_SETPOS_, 0, D32(BLOCK(object), 0x14) & 0xff);'),
    ('populate-caption', 'D32(BLOCK(object), 8) ? 0xf757 : 0xf752, text, 0x13);', 'D32(BLOCK(object), 8) ? 0xf752 : 0xf757, text, 0x13);'),
    ('populate-caption-room', '0xf757 : 0xf752, text, 0x13);', '0xf757 : 0xf752, text, 0x14);'),
    ('populate-running', '    if (D32(BLOCK(object), 8) == 0) return;\n    SERVICES->enable_control', '    SERVICES->enable_control'),
    ('populate-running-spin', '    SERVICES->enable_control(AT(object, 0x1664), 0);\n}', '}'),
    ('init-category', '    D32(object, 0x84) = 0xb;', '    D32(object, 0x84) = 0xa;'),
    ('init-bold', 'init_text(AT(object, 0x10ec), AT(object, 0x4c0));', 'init_text(AT(object, 0x10ec), AT(object, 0x220));'),
    ('init-edit-label', '    edit(object, 0x16a4, 0x125c);', '    edit(object, 0x16a4, 0x1314);'),
    ('init-check', '        check, AT(object, 0x4c0), 0x139,', '        check, AT(object, 0x4c0), 0x134,'),
    ('init-spin-range', 'UDM_SETRANGE_, 0, 0x1400ff);', 'UDM_SETRANGE_, 0, 0x1500ff);'),
    ('init-fit', '    fit(object, 0x1664);\n', ''),
    ('fit-repaint', 'rect.right - rect.left, rect.bottom - rect.top, 1);', 'rect.right - rect.left, rect.bottom - rect.top, 0);'),
    ('init-length-limit', 'EM_LIMITTEXT, 7, 0);', 'EM_LIMITTEXT, 6, 0);'),
    ('init-speed-limit', 'EM_LIMITTEXT, 3, 0);', 'EM_LIMITTEXT, 4, 0);'),
    ('init-buttons', '    PTR(object, 0x10e8) = AT(object, 0x183c);', '    PTR(object, 0x10e8) = AT(object, 0x1938);'),
    ('validate-length', 'D32(BLOCK(object), 0x14) = (uint32_t)SERVICES->to_long', 'D32(BLOCK(object), 0xc) = (uint32_t)SERVICES->to_long'),
    ('validate-buffer', 'SERVICES->to_long(SERVICES->get_buffer(&text, 0));\n    SERVICES->window_text_string(AT(object, 0x16a4)', 'SERVICES->to_long(SERVICES->get_buffer(&text, 1));\n    SERVICES->window_text_string(AT(object, 0x16a4)'),
    ('validate-loop', '    if (D32(BLOCK(object), 8) == 0) D32(BLOCK(object), 0x4c) = D32(object, 0x1830);', '    D32(BLOCK(object), 0x4c) = D32(object, 0x1830);'),
    ('validate-check', '    ((fs98_options_check_fn)PTR(block, 4))(block);\n', ''),
    ('validate-order', '    if (D32(block, 0x2c) != 0) failure = 0x119d;\n    else if (D32(block, 0x10) != 0) failure = 0x119c;',
     '    if (D32(block, 0x10) != 0) failure = 0x119c;\n    else if (D32(block, 0x2c) != 0) failure = 0x119d;'),
    ('error-zero', '    if (code != 0) {\n        uint8_t *block', '    if (1) {\n        uint8_t *block'),
    ('error-format', 'SERVICES->format_int(value, "%d", (int32_t)D32(block, 0x14));', 'SERVICES->format_int(value, "%u", (int32_t)D32(block, 0x14));'),
    ('error-copy-status', '            D32(BLOCK(object), 0x18) = D32(BLOCK(object), 0x10);', '            D32(BLOCK(object), 0x18) = 1;'),
    ('error-text', '            PTR(BLOCK(object), 0x1c) = value;', '            PTR(BLOCK(object), 0x1c) = "";'),
    ('error-limit', '            D32(BLOCK(object), 0x20) = D32(BLOCK(object), 0xc);', '            D32(BLOCK(object), 0x20) = D32(BLOCK(object), 0x14);'),
    ('error-block', 'fs98_handle((uint8_t *)BLOCK(object) + 0x18)))', 'fs98_handle((uint8_t *)BLOCK(object) + 0x10)))'),
    ('error-length-target', '                target = 0x119c;', '                target = 0x119d;'),
    ('error-speed-limit', '            D32(BLOCK(object), 0x3c) = 0x64;', '            D32(BLOCK(object), 0x3c) = 0x63;'),
    ('error-speed-edit', 'error_dialog(object, AT(object, 0x16a4),', 'error_dialog(object, AT(object, 0x170c),'),
    ('error-focus', '    return ((uint32_t (TC *)(void *, uint32_t))PTR(PTR(object, 0), 0xe0))(object, target);', '    return target;'),
]
DEMO = [
    ('demo-cancel-state', '    D32(object, 0x164c) = 2;', '    D32(object, 0x164c) = 1;'),
    ('demo-cancel-answer', '    if (block) block[0] = 0;', '    if (block) block[0] = 2;'),
    ('demo-cancel-null', '    if (block) block[0] = 0;', '    if (block != (void *)1) block[0] = 0;'),
    ('demo-cancel-slot', '    if (block) block[0] = 0;\n    ((void (TC *)(void *))PTR(PTR(object, 0), 0xec))(object);',
     '    if (block) block[0] = 0;\n    ((void (TC *)(void *))PTR(PTR(object, 0), 0xe8))(object);'),
    ('demo-read-message', 'SERVICES->send_message(LIST(object), LB_GETCURSEL_, 0, 0);\n    D32(BLOCK(object), 0x10) = pick;',
     'SERVICES->send_message(LIST(object), 0x18b, 0, 0);\n    D32(BLOCK(object), 0x10) = pick;'),
    ('demo-read-field', '    D32(BLOCK(object), 0x10) = pick;', '    D32(BLOCK(object), 0x14) = pick;'),
    ('demo-accept-state', '    D32(object, 0x164c) = 1;', '    D32(object, 0x164c) = 2;'),
    ('demo-accept-read', '    fs98_options_demo_read(object);\n    block', '    block'),
    ('demo-accept-answer', '    if (block) block[0] = 1;', '    if (block) block[0] = 0;'),
    ('demo-accept-early-block', '    D32(object, 0x164c) = 1;\n    fs98_options_demo_read(object);\n    block = BLOCK(object);',
     '    block = BLOCK(object);\n    D32(object, 0x164c) = 1;\n    fs98_options_demo_read(object);'),
    ('select-list-pick', '    SERVICES->list_text(AT(object, 0x1534), pick, &text);', '    SERVICES->list_text(AT(object, 0x1534), 0, &text);'),
    ('select-list-control', '    SERVICES->list_text(AT(object, 0x1534), pick, &text);', '    SERVICES->list_text(AT(object, 0x1554), pick, &text);'),
    ('select-text-edit', 'set_window_text(AT(object, 0x15e4), text.text);', 'set_window_text(AT(object, 0x157c), text.text);'),
    ('select-record-edit', 'set_window_text(AT(object, 0x157c), (const char *)', 'set_window_text(AT(object, 0x15e4), (const char *)'),
    ('select-pick-once', '    pick = SERVICES->send_message(LIST(object), LB_GETCURSEL_, 0, 0);\n    record =', '    record ='),
    ('select-data-message', 'LB_GETITEMDATA_, (uint32_t)pick, 0);', '0x189, (uint32_t)pick, 0);'),
    ('select-record-text', 'SERVICES->set_window_text(AT(object, 0x157c), (const char *)(uintptr_t)record);',
     'SERVICES->set_window_text(AT(object, 0x157c), (const char *)(uintptr_t)record + 0x100);'),
    ('select-no-destroy', '    text_cleanup(&state.frame);\n    fs98_options_unwind_leave(&state.frame);\n}\n/* 0x2239c730',
     '    fs98_options_unwind_leave(&state.frame);\n}\n/* 0x2239c730'),
    ('populate-reset', 'SERVICES->send_message(LIST(object), LB_RESETCONTENT_, 0, 0);\n    block',
     'SERVICES->send_message(LIST(object), LB_RESETCONTENT_ + 1, 0, 0);\n    block'),
    ('populate-records', '    record = PTR(block, 0x18);', '    record = PTR(block, 0x14);'),
    ('populate-signed', '    if ((int32_t)D32(block, 0x14) > 0) {', '    if (D32(block, 0x14) > 0) {'),
    ('populate-no-test', '    if ((int32_t)D32(block, 0x14) > 0) {', '    if (1) {'),
    ('populate-add-string', 'LB_ADDSTRING_, 0, fs98_handle(record));', 'LB_ADDSTRING_, 0, fs98_handle(record) + 0x100);'),
    ('populate-data-index', 'LB_SETITEMDATA_, (uint32_t)at, fs98_handle(record));', 'LB_SETITEMDATA_, (uint32_t)index, fs98_handle(record));'),
    ('populate-data-record', 'LB_SETITEMDATA_, (uint32_t)at, fs98_handle(record));', 'LB_SETITEMDATA_, (uint32_t)at, 0);'),
    ('populate-step', '            record += RECORD_SIZE;', '            record += RECORD_SIZE - 4;'),
    ('populate-count-once', '        } while (index < (int32_t)D32(BLOCK(object), 0x14));', '        } while (index < (int32_t)D32(block, 0x14));'),
    ('populate-count-le', '        } while (index < (int32_t)D32(BLOCK(object), 0x14));', '        } while (index <= (int32_t)D32(BLOCK(object), 0x14));'),
    ('populate-pick', 'LB_SETCURSEL_, D32(BLOCK(object), 0x10), 0);', 'LB_SETCURSEL_, 0, 0);'),
    ('populate-no-select', '    SERVICES->send_message(LIST(object), LB_SETCURSEL_, D32(BLOCK(object), 0x10), 0);\n    fs98_options_demo_select(object);',
     '    SERVICES->send_message(LIST(object), LB_SETCURSEL_, D32(BLOCK(object), 0x10), 0);'),
    ('has-null', '    if (block != 0 && block != (void *)(uintptr_t)0xcdcdcdcd) return 1;', '    if (block != (void *)(uintptr_t)0xcdcdcdcd) return 1;'),
    ('has-fill', '    if (block != 0 && block != (void *)(uintptr_t)0xcdcdcdcd) return 1;', '    if (block != 0) return 1;'),
    ('has-notify', '    SERVICES->notify_send(PTR(object, 0x10dc), "In', '    SERVICES->notify_send(PTR(object, 0x10e0), "In'),
    ('has-value', '                          "Bad m_pliveInfo = %lx\\npassed to dialog by core code", block);',
     '                          "Bad m_pliveInfo = %lx\\npassed to dialog by core code", 0);'),
    ('has-format', '"Bad m_pliveInfo = %lx\\npassed', '"Bad m_pliveInfo = %x\\npassed'),
    ('has-result', '                          "Bad m_pliveInfo = %lx\\npassed to dialog by core code", block);\n    return 0;',
     '                          "Bad m_pliveInfo = %lx\\npassed to dialog by core code", block);\n    return 1;'),
    ('init-skin', '            object, 0x14f, fs98_options_resource_module(), 0xf)) return 0;\n    SERVICES->init_art(AT(object, 0x144c)',
     '            object, 0x14f, fs98_options_resource_module(), 0xe)) return 0;\n    SERVICES->init_art(AT(object, 0x144c)'),
    ('init-skin-result', '            object, 0x14f, fs98_options_resource_module(), 0xf)) return 0;\n    SERVICES->init_art(AT(object, 0x144c)',
     '            object, 0x14f, fs98_options_resource_module(), 0xf)) return 1;\n    SERVICES->init_art(AT(object, 0x144c)'),
    ('init-no-base', '    SERVICES->base_init(object);\n    if (!((int32_t (TC *)(void *, int32_t, uint32_t, uint32_t))PTR(PTR(object, 0), 0xe4))(\n            object, 0x14f, fs98_options_resource_module(), 0xf)) return 0;\n    SERVICES->init_art(AT(object, 0x144c)',
     '    if (!((int32_t (TC *)(void *, int32_t, uint32_t, uint32_t))PTR(PTR(object, 0), 0xe4))(\n            object, 0x14f, fs98_options_resource_module(), 0xf)) return 0;\n    SERVICES->init_art(AT(object, 0x144c)'),
    ('init-art', 'SERVICES->init_art(AT(object, 0x144c), 0xf831,', 'SERVICES->init_art(AT(object, 0x144c), 0xf832,'),
    ('init-button-xy', 'fs98_options_resource_module(), 0, 0, empty);', 'fs98_options_resource_module(), 1, 1, empty);'),
    ('init-button-order', '    button(object, 0x10e4);\n    button(object, 0x11e0);', '    button(object, 0x11e0);\n    button(object, 0x10e4);'),
    ('init-edit-label', '0xff0000, 0, 0);\n}', '0xff0000, AT(object, 0x12dc), 0);\n}'),
    ('init-edit-font', 'SERVICES->base_font(2), 0xffffff', 'SERVICES->base_font(1), 0xffffff'),
    ('init-edit-order', '    SERVICES->init_text(AT(object, 0x12dc), AT(object, 0x370));\n    edit(object, 0x157c);',
     '    edit(object, 0x157c);\n    SERVICES->init_text(AT(object, 0x12dc), AT(object, 0x370));'),
    ('init-list-label', 'AT(object, 0x450), AT(object, 0x1394));', 'AT(object, 0x450), AT(object, 0x12dc));'),
    ('init-list-font', 'SERVICES->init_list(AT(object, 0x1534), AT(object, 0x450)', 'SERVICES->init_list(AT(object, 0x1534), AT(object, 0x370)'),
    ('init-notify', '    PTR(object, 0x10dc) = fs98_options_new_notify();\n    if (!fs98_options_demo_has',
     '    fs98_options_new_notify();\n    if (!fs98_options_demo_has'),
    ('init-no-check', '    if (!fs98_options_demo_has_descriptor(object)) return 0;\n    fs98_options_demo_populate', '    fs98_options_demo_populate'),
    ('init-result', '    fs98_options_demo_populate(object);\n    return 1;', '    fs98_options_demo_populate(object);\n    return 2;'),
]
DISPLAY = [
    # the check boxes' Init
    ('check-bitmap', 'check, AT(page, 0x4c0), 0x139, PTR(page, 0x10fc), PTR(page, 0x10dc), module);', 'check, AT(page, 0x4c0), 0x13a, PTR(page, 0x10fc), PTR(page, 0x10dc), module);'),
    ('check-dib-palette', 'check, AT(page, 0x4c0), 0x139, PTR(page, 0x10fc), PTR(page, 0x10dc), module);', 'check, AT(page, 0x4c0), 0x139, PTR(page, 0x10dc), PTR(page, 0x10fc), module);'),
    ('check-font', 'check, AT(page, 0x4c0), 0x139,', 'check, AT(page, 0x4b0), 0x139,'),
    # Aircraft
    ('aircraft-read-shown', '    if (D32(page, 0x1100) == 0) return;\n    D32(PART(page), 0x10) = D32(page, 0x1298);', '    D32(PART(page), 0x10) = D32(page, 0x1298);'),
    ('aircraft-read-word', '    D32(PART(page), 0x28) = D32(page, 0x14f0);', '    D32(PART(page), 0x24) = D32(page, 0x14f0);'),
    ('aircraft-read-state', '    D32(PART(page), 0x20) = D32(page, 0x15b8);', '    D32(PART(page), 0x20) = D32(page, 0x15b4);'),
    ('aircraft-populate-order', '    SERVICES->set_checked(AT(page, 0x1434), (int32_t)D32(PART(page), 0x28));\n    SERVICES->set_checked(AT(page, 0x136c), (int32_t)D32(PART(page), 0x18));',
     '    SERVICES->set_checked(AT(page, 0x136c), (int32_t)D32(PART(page), 0x18));\n    SERVICES->set_checked(AT(page, 0x1434), (int32_t)D32(PART(page), 0x28));'),
    ('aircraft-populate-word', 'SERVICES->set_checked(AT(page, 0x14fc), (int32_t)D32(PART(page), 0x20));', 'SERVICES->set_checked(AT(page, 0x14fc), (int32_t)D32(PART(page), 0x10));'),
    ('aircraft-init-font', '    SERVICES->init_text(AT(page, 0x1124), AT(page, 0x220));\n    check_init(page, 0x11dc);', '    SERVICES->init_text(AT(page, 0x1124), AT(page, 0x370));\n    check_init(page, 0x11dc);'),
    ('aircraft-init-box', '    check_init(page, 0x1434);\n    check_init(page, 0x14fc);', '    check_init(page, 0x14fc);\n    check_init(page, 0x14fc);'),
    ('aircraft-init-populate', '    check_init(page, 0x14fc);\n    fs98_options_display_aircraft_populate(page);', '    check_init(page, 0x14fc);'),
    # Map
    ('map-read-shown', '    if (D32(page, 0x1100) == 0) return;\n    D32(PART(page), 0x10) = D32(page, 0x1398);', '    if (D32(page, 0x1100) != 0) return;\n    D32(PART(page), 0x10) = D32(page, 0x1398);'),
    ('map-read-pick', '    D32(PART(page), 8) = pick;', '    D32(PART(page), 0xc) = pick;'),
    ('map-read-message', 'send_message(D32(page, 0x12b4), CB_GETCURSEL_, 0, 0);\n    D32(PART(page), 8) = pick;', 'send_message(D32(page, 0x12b4), 0x146, 0, 0);\n    D32(PART(page), 8) = pick;'),
    ('map-read-late', '    D32(PART(page), 0x10) = D32(page, 0x1398);\n    pick = (uint32_t)SERVICES->send_message(D32(page, 0x12b4), CB_GETCURSEL_, 0, 0);',
     '    pick = (uint32_t)SERVICES->send_message(D32(page, 0x12b4), CB_GETCURSEL_, 0, 0);\n    D32(PART(page), 0x10) = D32(page, 0x1398);'),
    ('map-populate-pick', 'CB_SETCURSEL_, D32(PART(page), 8), 0);\n}\n/* 0x223930e0', 'CB_SETCURSEL_, D32(PART(page), 0x10), 0);\n}\n/* 0x223930e0'),
    ('map-init-label', 'AT(page, 0x11dc));\n    SERVICES->send_message(D32(page, 0x12b4), CB_SETCURSEL_, 0, 0);\n    check_init(page, 0x12dc);', 'AT(page, 0x1124));\n    SERVICES->send_message(D32(page, 0x12b4), CB_SETCURSEL_, 0, 0);\n    check_init(page, 0x12dc);'),
    ('map-init-cursel', '    SERVICES->send_message(D32(page, 0x12b4), CB_SETCURSEL_, 0, 0);\n    check_init(page, 0x12dc);', '    check_init(page, 0x12dc);'),
    # Scenery
    ('scenery-read-word', '{0x15c4, 0x40}, {0x168c, 0x48}', '{0x15c4, 0x44}, {0x168c, 0x48}'),
    ('scenery-read-state', 'D32(page, s_scenery[index][0] + 0xbc);', 'D32(page, s_scenery[index][0] + 0xb8);'),
    ('scenery-read-shown', '    if (D32(page, 0x1100) == 0) return;\n    for (index = 0; index < 10; ++index)\n        D32(PART', '    for (index = 0; index < 10; ++index)\n        D32(PART'),
    ('scenery-populate-order', 'static const uint32_t order[] = {0, 9, 1, 2,', 'static const uint32_t order[] = {0, 1, 9, 2,'),
    ('scenery-populate-enable', '    fs98_options_display_scenery_enable(page);\n}', '}'),
    ('scenery-enable-state', '    int32_t on = D32(page, 0x1428) != 0;', '    int32_t on = D32(page, 0x1360) != 0;'),
    ('scenery-enable-box', '    SERVICES->enable_control(AT(page, 0x18e4), on);', '    SERVICES->enable_control(AT(page, 0x181c), on);'),
    ('scenery-enable-value', '    int32_t on = D32(page, 0x1428) != 0;', '    int32_t on = (int32_t)D32(page, 0x1428);'),
    ('scenery-init-count', '    for (index = 0; index < 10; ++index) check_init(page, s_scenery[index][0]);', '    for (index = 0; index < 9; ++index) check_init(page, s_scenery[index][0]);'),
    # Hardware
    ('hardware-read-shown', '    if (D32(page, 0x1100) == 0) return;\n    D32(PART(page), 0x10) = D32(page, 0x1498);', '    D32(PART(page), 0x10) = D32(page, 0x1498);'),
    ('hardware-read-box', '    D32(PART(page), 0x38) = D32(page, 0x17ec);', '    D32(PART(page), 0x38) = D32(page, 0x1724);'),
    ('hardware-read-modes', 'send_message(D32(page, 0x13b4), CB_GETCURSEL_, 0, 0);\n    D32(PART(page), 0x2c) = pick;', 'send_message(D32(page, 0x12b4), CB_GETCURSEL_, 0, 0);\n    D32(PART(page), 0x2c) = pick;'),
    ('hardware-read-order', '    D32(PART(page), 0x3c) = D32(page, 0x1724);\n    pick', '    pick'),
    ('fill-room-test', '    if (D32(PART(page), room) != 0) {', '    if ((int32_t)D32(PART(page), room) > 0) {'),
    ('fill-end', '            if (name == 0) break;\n', ''),
    ('fill-room-signed', '        } while (index < D32(PART(page), room));', '        } while ((int32_t)index < (int32_t)D32(PART(page), room));'),
    ('fill-room-once', '    if (D32(PART(page), room) != 0) {\n        do {\n            uint32_t name = ((uint32_t *)PTR(PART(page), names))[index];\n            if (name == 0) break;\n            SERVICES->send_message(D32(page, window), CB_ADDSTRING_, 0, name);\n            ++index;\n        } while (index < D32(PART(page), room));', '    uint32_t once = D32(PART(page), room);\n    if (once != 0) {\n        do {\n            uint32_t name = ((uint32_t *)PTR(PART(page), names))[index];\n            if (name == 0) break;\n            SERVICES->send_message(D32(page, window), CB_ADDSTRING_, 0, name);\n            ++index;\n        } while (index < once);'),
    ('fill-stop-early', '            ++index;\n        } while (index < D32(PART(page), room));', '            ++index;\n        } while (index < D32(PART(page), room) && index < 1);'),
    ('fill-reset', 'CB_RESETCONTENT_, 0, 0);\n    if', 'CB_RESETCONTENT_ + 1, 0, 0);\n    if'),
    ('fill-chosen', '    SERVICES->send_message(D32(page, window), CB_SETCURSEL_, D32(PART(page), chosen), 0);', '    SERVICES->send_message(D32(page, window), CB_SETCURSEL_, index, 0);'),
    ('fill-modes-list', 'fill(page, 0x13b4, 0x24, 0x28, 0x2c); }', 'fill(page, 0x13b4, 0x18, 0x28, 0x2c); }'),
    ('list-drivers-clear', '    D32(PART(page), 0x20) = 0;\n    ((fs98_options_block_fn)PTR(PART(page), 0))', '    ((fs98_options_block_fn)PTR(PART(page), 0))'),
    ('list-drivers-callback', '((fs98_options_block_fn)PTR(PART(page), 0))(PART(page));', '((fs98_options_block_fn)PTR(PART(page), 8))(PART(page));'),
    ('list-drivers-enable', 'SERVICES->enable_control(AT(page, 0x13dc), (int32_t)D32(PART(page), 0x30));', 'SERVICES->enable_control(AT(page, 0x13dc), 1);'),
    ('list-modes-clear', '    D32(PART(page), 0x2c) = 0;\n', '    D32(PART(page), 0x2c) = 1;\n'),
    ('list-modes-enable', '    SERVICES->enable_control(AT(page, 0x1730), (int32_t)D32(PART(page), 0x30));\n', ''),
    ('populate-flag', '    if (D32(PART(page), 0x10) != 0) {\n        SERVICES->set_checked(AT(page, 0x13dc), 1);', '    if (D32(PART(page), 0x14) != 0) {\n        SERVICES->set_checked(AT(page, 0x13dc), 1);'),
    ('populate-box', '    SERVICES->set_checked(AT(page, 0x1668), (int32_t)D32(PART(page), 0x3c));', '    SERVICES->set_checked(AT(page, 0x1668), (int32_t)D32(PART(page), 0x38));'),
    ('accelerate-state', '    accelerated(page, D32(page, 0x1498) != 0);', '    accelerated(page, D32(page, 0x1498) == 0);'),
    ('accelerate-count', '    fs98_options_display_hardware_list_modes(page);\n    ++D32(PART(page), 0x14);\n}\n/* 0x22393ac0', '    fs98_options_display_hardware_list_modes(page);\n}\n/* 0x22393ac0'),
    ('refresh-callback', '    ((fs98_options_block_fn)PTR(PART(page), 8))(PART(page));', '    ((fs98_options_block_fn)PTR(PART(page), 4))(PART(page));'),
    ('driver-no-read', '    fs98_options_display_hardware_read(page);\n    fs98_options_display_hardware_list_modes(page);\n    ++', '    fs98_options_display_hardware_list_modes(page);\n    ++'),
    ('changed-count', '{ ++D32(PART(page), 0x14); }', '{ D32(PART(page), 0x14) = 1; }'),
    ('hardware-init-button', 'AT(page, 0x610), 0x137, PTR(page, 0x10fc),', 'AT(page, 0x610), 0x132, PTR(page, 0x10fc),'),
    ('hardware-init-group', 'SERVICES->init_group(AT(page, 0x17f8), AT(page, 0x760));', 'SERVICES->init_group(AT(page, 0x17f8), AT(page, 0x370));'),
    ('hardware-init-order', '    fs98_options_display_hardware_list_drivers(page);\n    fs98_options_display_hardware_list_modes(page);\n}\n\n/* ---- the dialog',
     '    fs98_options_display_hardware_list_modes(page);\n    fs98_options_display_hardware_list_drivers(page);\n}\n\n/* ---- the dialog'),
    # the dialog
    ('cancel-state', '    D32(object, 0x21c0) = 2;', '    D32(object, 0x21c0) = 1;'),
    ('cancel-answer', '    block[0] = 0;\n    ((void (TC *)(void *))PTR(vtable, 0xec))(object);', '    block[0] = 2;\n    ((void (TC *)(void *))PTR(vtable, 0xec))(object);'),
    ('read-page', '    fs98_options_display_map_read(PTR(object, 0x21b4));', '    fs98_options_display_map_read(PTR(object, 0x21b8));'),
    ('error-value', '    return fs98_options_no_error(PTR(object, 0x21bc)) != 0;', '    return fs98_options_no_error(PTR(object, 0x21bc)) == 0;'),
    ('accept-key', 'SERVICES->async_key_state(VK_RETURN_) & 1)', 'SERVICES->async_key_state(VK_RETURN_) & 0x8000)'),
    ('accept-focus', 'SERVICES->set_focus(PTR(object, 0x10e0));', 'SERVICES->set_focus(AT(object, 0x10e0));'),
    ('accept-state', '    D32(object, 0x21c0) = 1;', '    D32(object, 0x21c0) = 2;'),
    ('accept-no-read', '    D32(object, 0x21c0) = 1;\n    fs98_options_display_read(object);', '    D32(object, 0x21c0) = 1;'),
    ('accept-and', 'if (fs98_options_check(object) == 0 || fs98_options_display_error(object) == 0) {', 'if (fs98_options_check(object) == 0) {'),
    ('close-tab-slot', '((void (TC *)(void *))PTR(PTR(object, TAB), 0xc4))(AT(object, TAB));', '((void (TC *)(void *))PTR(PTR(object, TAB), 0xc8))(AT(object, TAB));'),
    ('close-notify-flags', '    if (notify) ((void *(TC *)(void *, uint32_t))PTR(PTR(notify, 0), 4))(notify, 1);', '    if (notify) ((void *(TC *)(void *, uint32_t))PTR(PTR(notify, 0), 4))(notify, 0);'),
    ('close-notify-clear', '    D32(object, 0x21ac) = 0;\n    SERVICES->close(object);', '    SERVICES->close(object);'),
    ('attach-part', 'static const uint32_t parts[] = {0xc, 0x38, 0x4c, 0xa0};', 'static const uint32_t parts[] = {0xc, 0x38, 0x4c, 0xa4};'),
    ('attach-ok', '    PTR(object, 0x10e0) = AT(object, 0x10e4);', '    PTR(object, 0x10e0) = AT(object, 0x11e0);'),
    ('new-page-null-construct', '    if (page) page = construct(page, object);', '    if (page) page = construct(page, 0);'),
    ('new-page-init', '    SERVICES->page_init(page, 9);', '    SERVICES->page_init(page, 8);'),
    ('init-descriptor', '    if (!fs98_options_has_descriptor(object)) return 0;\n    SERVICES->init_art', '    SERVICES->init_art'),
    ('init-button-xy', 'AT(object, 0x7e8), 1, 0xffffffff, fs98_options_resource_module(), 0, 0, empty);\n    SERVICES->init_button(AT(object, 0x11e0)', 'AT(object, 0x7e8), 1, 0xffffffff, fs98_options_resource_module(), 1, 1, empty);\n    SERVICES->init_button(AT(object, 0x11e0)'),
    ('init-tab-font', '    font = SERVICES->base_font(0xa);', '    font = SERVICES->base_font(2);'),
    ('init-tab-color', '0, 0xc4c4c4,\n', '0, 0xc4c4c5,\n'),
    ('init-tab-extent', '                       5, 0x1d, 0x47, -1, module, 0);', '                       5, 0x1d, 0x47, 0, module, 0);'),
    ('init-frame-vtable', '    ((void (TC *)(void *, int32_t, int32_t, int32_t, int32_t, int32_t, uint32_t))PTR(vtable, 0xe8))(', '    ((void (TC *)(void *, int32_t, int32_t, int32_t, int32_t, int32_t, uint32_t))PTR(PTR(object, 0), 0xe8))('),
    ('init-frame-size', '        object, 0x150, 0x1d, 0x47, 0x1a8, 0x121,', '        object, 0x150, 0x1d, 0x47, 0x1a8, 0x120,'),
    ('init-page-size', '    new_page(object, 0x19ac, fs98_options_display_scenery_construct, 0x21b8);', '    new_page(object, 0x18ac, fs98_options_display_scenery_construct, 0x21b8);'),
    ('init-title-room', 'titles[index][0], title, 0x1d);', 'titles[index][0], title, 0x1c);'),
    ('init-title-word', '{0xf765, 0xac}};', '{0xf765, 0xa0}};'),
    ('init-title-module', 'SERVICES->load_string_a(D32(object, 0x80), titles', 'SERVICES->load_string_a(fs98_options_resource_module(), titles'),
    ('init-helper', '    SERVICES->helper_init(AT(object, 0x211c), AT(object, TAB));\n', ''),
    ('init-last-page', 'SERVICES->set_last_page(AT(object, TAB), PTR(object, 0x21bc));', 'SERVICES->set_last_page(AT(object, TAB), PTR(object, 0x21b0));'),
    ('init-active-tab', 'SERVICES->set_active_tab(AT(object, TAB), (int32_t)D32(BLOCK(object), 8), 0);', 'SERVICES->set_active_tab(AT(object, TAB), 0, 0);'),
    ('init-tab-pointer', '    PTR(object, 0x7c) = AT(object, TAB);\n', ''),
    ('init-show', '    SERVICES->show_window(object, 1);\n    return 1;', '    SERVICES->show_window(object, 5);\n    return 1;'),
]
PREFS = [
    ('prefs-page-button-bitmap', 'AT(page, 0x6f0), 0x137, PTR(page, 0x10fc),', 'AT(page, 0x6f0), 0x132, PTR(page, 0x10fc),'),
    ('prefs-combo-cursel', '    SERVICES->send_message(D32(page, at + 0x20), CB_SETCURSEL_, 0, 0);', '    SERVICES->send_message(D32(page, at + 0x24), CB_SETCURSEL_, 0, 0);'),
    ('prefs-check-bitmap', 'check, AT(page, 0x4c0), 0x139, PTR(page, 0x10fc)', 'check, AT(page, 0x4c0), 0x138, PTR(page, 0x10fc)'),
    # General
    ('general-choose-test', 'CB_GETCURSEL_, 0, 0) == 0;\n    SERVICES->enable_control(AT(page, 0x166c), first);', 'CB_GETCURSEL_, 0, 0) == 1;\n    SERVICES->enable_control(AT(page, 0x166c), first);'),
    ('general-choose-window', 'int32_t first = SERVICES->send_message(D32(page, 0x1534)', 'int32_t first = SERVICES->send_message(D32(page, 0x14ec)'),
    ('general-choose-second', '    SERVICES->enable_control(AT(page, 0x1768), !first);', '    SERVICES->enable_control(AT(page, 0x1768), first);'),
    ('general-first-slot', '((fs98_options_block_fn)PTR(PART(page), 4))(PTR(page, 0x111c));\n    SERVICES->set_focus(AT(page, 0x1768));', '((fs98_options_block_fn)PTR(PART(page), 8))(PTR(page, 0x111c));\n    SERVICES->set_focus(AT(page, 0x1768));'),
    ('general-first-argument', '((fs98_options_block_fn)PTR(PART(page), 4))(PTR(page, 0x111c));\n    SERVICES->set_focus(AT(page, 0x1768));', '((fs98_options_block_fn)PTR(PART(page), 4))(PART(page));\n    SERVICES->set_focus(AT(page, 0x1768));'),
    ('general-second-focus', '    SERVICES->set_focus(AT(page, 0x166c));\n}', '    SERVICES->set_focus(AT(page, 0x1768));\n}'),
    ('general-read-shown', '    if (D32(page, 0x1100) == 0) return;\n    D32(PART(page), 0x28) = D32(page, 0x1660);', '    D32(PART(page), 0x28) = D32(page, 0x1660);'),
    ('general-read-inverted', '    D32(PART(page), 0x40) = D32(page, 0x1920) == 0;', '    D32(PART(page), 0x40) = D32(page, 0x1920) != 0;'),
    ('general-read-box', '    D32(PART(page), 0x58) = D32(page, 0x1b78);', '    D32(PART(page), 0x58) = D32(page, 0x1c40);'),
    ('general-read-combo', '    value = pick(page, 0x1534);\n    D32(PART(page), 0x10) = value;', '    value = pick(page, 0x157c);\n    D32(PART(page), 0x10) = value;'),
    ('general-populate-inverted', 'SERVICES->set_checked(AT(page, 0x192c), D32(PART(page), 0x38) == 0);', 'SERVICES->set_checked(AT(page, 0x192c), (int32_t)D32(PART(page), 0x38));'),
    ('general-populate-combo', 'SERVICES->send_message(D32(page, 0x157c), CB_SETCURSEL_, D32(PART(page), 0x20), 0);', 'SERVICES->send_message(D32(page, 0x157c), CB_SETCURSEL_, D32(PART(page), 0x18), 0);'),
    ('general-populate-choose', '    fs98_options_prefs_general_choose(page);\n}\n/* 0x223960d0', '}\n/* 0x223960d0'),
    ('general-error-shown', '    if (D32(page, 0x1100) == 0) return 0;\n    for (index = 0; index < 7; ++index) {', '    for (index = 0; index < 7; ++index) {'),
    ('general-error-order', '{0x24, 0x15a4, 0x15c4}, {0x2c, 0x19f4, 0x1a14}', '{0x2c, 0x19f4, 0x1a14}, {0x24, 0x15a4, 0x15c4}'),
    ('general-error-window', '{0x44, 0x1128, 0x1148}', '{0x44, 0x1128, 0x1144}'),
    ('general-error-dismissed', '        if (D32(page, 0x8c) == 0) continue;', '        if (D32(page, 0x8c) == 0) return 0;'),
    ('general-error-tab', 'SERVICES->set_active_tab(PTR(page, 0x110c), (int32_t)D32(page, 0x1108), 0);', 'SERVICES->set_active_tab(PTR(page, 0x110c), 0, 0);'),
    ('general-error-select', 'EM_SETSEL_, 0, 0xffffffff);', 'EM_SETSEL_, 0, 0);'),
    ('general-error-result', '        return D32(page, 0x8c);\n    }\n    return 0;', '        return 1;\n    }\n    return 0;'),
    ('general-init-label', '    combo(page, 0x155c, 0x11f0);', '    combo(page, 0x155c, 0x1360);'),
    ('general-init-button', '    page_button(page, 0x1768);\n    page_button(page, 0x166c);', '    page_button(page, 0x166c);\n    page_button(page, 0x1768);'),
    ('general-init-group', 'SERVICES->init_group(AT(page, 0x1418), AT(page, 0x760));\n    fs98_options_prefs_general_populate', 'SERVICES->init_group(AT(page, 0x1418), AT(page, 0x370));\n    fs98_options_prefs_general_populate'),
    # Instrument
    ('instrument-read-inverted', '    D32(PART(page), 0x20) = D32(page, 0x12a8) == 0;', '    D32(PART(page), 0x20) = D32(page, 0x12a8);'),
    ('instrument-read-word', '    D32(PART(page), 0x10) = D32(page, 0x1438);', '    D32(PART(page), 0x14) = D32(page, 0x1438);'),
    ('instrument-populate-box', 'SERVICES->set_checked(AT(page, 0x1444), (int32_t)D32(PART(page), 0x18));', 'SERVICES->set_checked(AT(page, 0x1444), (int32_t)D32(PART(page), 0x10));'),
    ('instrument-init-order', '    check_init(page, 0x1444);\n    check_init(page, 0x137c);', '    check_init(page, 0x137c);\n    check_init(page, 0x1444);'),
    # International
    ('international-read-box', '    D32(PART(page), 0x24) = D32(page, 0x1708);', '    D32(PART(page), 0x24) = D32(page, 0x1704);'),
    ('international-read-code', '    case 0: D32(PART(page), 0x18) = 1; break;', '    case 0: D32(PART(page), 0x18) = 0; break;'),
    ('international-read-default', '    case 1: D32(PART(page), 0x10) = 3; break;\n    default: break;', '    case 1: D32(PART(page), 0x10) = 3; break;\n    default: D32(PART(page), 0x10) = 2; break;'),
    ('international-populate-code', '    case 2: SERVICES->send_message(D32(page, 0x1624), CB_SETCURSEL_, 0, 0); break;', '    case 2: SERVICES->send_message(D32(page, 0x1624), CB_SETCURSEL_, 1, 0); break;'),
    ('international-populate-first', 'SERVICES->send_message(D32(page, 0x1594), CB_SETCURSEL_, D32(PART(page), 8), 0);', 'SERVICES->send_message(D32(page, 0x1594), CB_SETCURSEL_, D32(PART(page), 0x10), 0);'),
    ('international-init-hide', '    if (D32(PART(page), 0x1c) == 0) SERVICES->show_window(AT(page, 0x164c), 0);', '    if (D32(PART(page), 0x18) == 0) SERVICES->show_window(AT(page, 0x164c), 0);'),
    ('international-init-font', '    SERVICES->init_text(AT(page, 0x1404), AT(page, 0x220));', '    SERVICES->init_text(AT(page, 0x1404), AT(page, 0x370));'),
    # Display
    ('pdisplay-read-box', '    D32(PART(page), 0x34) = D32(page, 0x11e4);\n    value = pick(page, 0x15c8);', '    D32(PART(page), 0x34) = D32(page, 0x11e0);\n    value = pick(page, 0x15c8);'),
    ('pdisplay-populate-signed', '    if ((int32_t)D32(PART(page), 0xc) > 0) {', '    if (D32(PART(page), 0xc) > 0) {'),
    ('pdisplay-populate-stride', 'D32(PART(page), 8) + (uint32_t)index * 0x80);', 'D32(PART(page), 8) + (uint32_t)index * 0x7c);'),
    ('pdisplay-populate-count', '        } while (index < (int32_t)D32(PART(page), 0xc));', '        } while (index <= (int32_t)D32(PART(page), 0xc));'),
    ('pdisplay-populate-box', 'SERVICES->set_checked(AT(page, 0x1128), (int32_t)D32(PART(page), 0x34));', 'SERVICES->set_checked(AT(page, 0x1128), (int32_t)D32(PART(page), 0x10));'),
    ('pdisplay-changed-slot', '((fs98_options_block_fn)PTR(PART(page), 0x14))(PTR(page, 0x111c));', '((fs98_options_block_fn)PTR(PART(page), 4))(PTR(page, 0x111c));'),
    ('pdisplay-button-read', '    fs98_options_prefs_display_read(page);\n    ((fs98_options_block_fn)PTR(PART(page), 4))', '    ((fs98_options_block_fn)PTR(PART(page), 4))'),
    ('pdisplay-button-focus', '    SERVICES->set_focus(AT(page, 0x15f0));', '    SERVICES->set_focus(AT(page, 0x1128));'),
    ('pdisplay-preset-pick', '    value = pick(page, 0x1538);\n    D32(PART(page), 0x10) = value;\n    changed(page);', '    value = pick(page, 0x15c8);\n    D32(PART(page), 0x10) = value;\n    changed(page);'),
    ('pdisplay-other-clear', '    D32(PART(page), 0x1c) = value;\n    D32(PART(page), 0x10) = 0;', '    D32(PART(page), 0x1c) = value;'),
    ('pdisplay-box-state', '    D32(PART(page), 0x34) = D32(page, 0x11e4);\n    D32(PART(page), 0x10) = 0;', '    D32(PART(page), 0x34) = 1;\n    D32(PART(page), 0x10) = 0;'),
    ('pdisplay-init-help', '    D32(page, 0x84) = 0xd;', '    D32(page, 0x84) = 0xb;'),
    ('pdisplay-init-label', '    combo(page, 0x1518, 0x12a8);', '    combo(page, 0x1518, 0x11f0);'),
    # Sound
    ('sound-read-shown', '    if (D32(page, 0x1100) == 0) return;\n    for (index = 0; index < 5; ++index) {\n        uint32_t box', '    for (index = 0; index < 5; ++index) {\n        uint32_t box'),
    ('sound-read-sign', 'int32_t sign = D32(page, box + 0xbc) != 0 ? 1 : -1;', 'int32_t sign = D32(page, box + 0xbc) != 0 ? 1 : 1;'),
    ('sound-read-scale', '(long double)position * (long double)s_hundredth;', '(long double)position / (long double)s_hundred;'),
    ('sound-read-word', '{0x1354, 4}, {0x189c, 0x14}', '{0x1354, 4}, {0x189c, 0x18}'),
    ('sound-ftol', 'return (int32_t)(uint32_t)(uint64_t)(int64_t)value;', 'return (int32_t)value;'),
    ('sound-populate-abs', 'ftol(fabsl((long double)volume) * (long double)s_hundred));', 'ftol((long double)volume * (long double)s_hundred));'),
    ('sound-populate-on', 'SERVICES->set_checked(AT(page, box), F64(SOUND(page), s_sound[index][1]) > 0.0);', 'SERVICES->set_checked(AT(page, box), F64(SOUND(page), s_sound[index][1]) >= 0.0);'),
    ('sound-populate-nan', 'SERVICES->enable_control(AT(page, box + 0xc8), F64(SOUND(page), s_sound[index][1]) > 0.0);', 'SERVICES->enable_control(AT(page, box + 0xc8), !(F64(SOUND(page), s_sound[index][1]) <= 0.0));'),
    ('sound-box-state', 'SERVICES->enable_control(AT(page, box + 0xc8), (int32_t)D32(page, box + 0xbc));', 'SERVICES->enable_control(AT(page, box + 0xc8), D32(page, box + 0xbc) != 0);'),
    ('sound-init-range', 'SERVICES->set_scroll_range(AT(page, box + 0xc8), 1, 0x64);', 'SERVICES->set_scroll_range(AT(page, box + 0xc8), 0, 0x64);'),
    ('sound-init-slider', '6, 0x1a, 6, 8, 0, -1, fs98_options_resource_module());', '6, 0x1a, 6, 8, 0, 0, fs98_options_resource_module());'),
    ('sound-init-font', '    SERVICES->init_text(AT(page, 0x11e4), AT(page, 0x220));', '    SERVICES->init_text(AT(page, 0x11e4), AT(page, 0x370));'),
    # Flight Options
    ('flight-read-word', '    D32(PART(page), 0x18) = D32(page, 0x135c);', '    D32(PART(page), 0x18) = D32(page, 0x1358);'),
    ('flight-populate-word', 'SERVICES->set_checked(AT(page, 0x1430), (int32_t)D32(PART(page), 8));', 'SERVICES->set_checked(AT(page, 0x1430), (int32_t)D32(PART(page), 0xc));'),
    ('flight-init-group', 'SERVICES->init_group(AT(page, 0x1124), AT(page, 0x220));', 'SERVICES->init_group(AT(page, 0x1124), AT(page, 0x760));'),
    # the dialog
    ('prefs-cancel-state', '    D32(object, 0x2354) = 2;', '    D32(object, 0x2354) = 0;'),
    ('prefs-read-page', '    fs98_options_prefs_sound_read(PTR(object, 0x2348));', '    fs98_options_prefs_sound_read(PTR(object, 0x2344));'),
    ('prefs-error-general', '    if (fs98_options_prefs_general_error(PTR(object, 0x2338))) return 1;', '    if (fs98_options_no_error(PTR(object, 0x2338))) return 1;'),
    ('prefs-accept-focus', 'SERVICES->set_focus(PTR(object, 0x2350));', 'SERVICES->set_focus(AT(object, 0x11dc));'),
    ('prefs-accept-error', 'if (fs98_options_check(object) == 0 || fs98_options_prefs_error(object) == 0) {', 'if (fs98_options_check(object) == 0) {'),
    ('prefs-close-notify', '    notify = PTR(object, 0x2334);', '    notify = PTR(object, 0x2330);'),
    ('prefs-defaults-fill', '    if (defaults == 0 || defaults == 0xcdcdcdcd) {', '    if (defaults == 0) {'),
    ('prefs-defaults-tab', '    if (tab <= 5) D32(BLOCK(object), 8) = tab;', '    if ((int32_t)tab <= 5) D32(BLOCK(object), 8) = tab;'),
    ('prefs-defaults-argument', '((fs98_options_block_fn)PTR(BLOCK(object), 0xc))(BLOCK(object));', '((fs98_options_block_fn)PTR(BLOCK(object), 0xc))(object);'),
    ('prefs-defaults-order', 'static const uint32_t pages[] = {0x2338, 0x233c, 0x2340, 0x2348, 0x234c, 0x2344};', 'static const uint32_t pages[] = {0x2338, 0x233c, 0x2340, 0x2344, 0x2348, 0x234c};'),
    ('prefs-defaults-shown', '        if (D32(PTR(object, pages[index]), 0x1100) != 0) populate', '        populate'),
    ('prefs-defaults-text', '"Bad m_pliveInfo->set_defaults in OnBnDefaults", 0, 0);', '"Bad m_pliveInfo->set_defaults in OnBnDefaults", 0, 1);'),
    ('prefs-attach-part', '    PTR(PTR(object, 0x2340), 0x1118) = (uint8_t *)BLOCK(object) + 0x98;', '    PTR(PTR(object, 0x2340), 0x1118) = (uint8_t *)BLOCK(object) + 0x9c;'),
    ('prefs-attach-cancel', '    PTR(PTR(object, 0x2348), 0x1128) = cancel;', '    PTR(PTR(object, 0x2348), 0x1128) = ok;'),
    ('prefs-attach-ok', '    PTR(object, 0x2350) = ok;', '    PTR(object, 0x2350) = cancel;'),
    ('prefs-init-defaults-button', 'AT(object, 0x7e8), 1, 0xffffffff, fs98_options_resource_module(), 1, 1, empty);\n    PTR(object, 0x2334)', 'AT(object, 0x7e8), 1, 0xffffffff, fs98_options_resource_module(), 0, 0, empty);\n    PTR(object, 0x2334)'),
    ('prefs-init-title', '{0xf75c, 0xc0, 0x2344}', '{0xf75c, 0xc4, 0x2344}'),
    ('prefs-init-page-order', '    new_page(object, 0x16ec, fs98_options_prefs_display_construct, 0x2344);\n    new_page(object, 0x2dbc, fs98_options_prefs_sound_construct, 0x2348);',
     '    new_page(object, 0x2dbc, fs98_options_prefs_sound_construct, 0x2348);\n    new_page(object, 0x16ec, fs98_options_prefs_display_construct, 0x2344);'),
    ('prefs-init-helpers', 'for (index = 0; index < 6; ++index) SERVICES->helper_init(', 'for (index = 0; index < 5; ++index) SERVICES->helper_init('),
    ('prefs-init-last', 'SERVICES->set_last_page(AT(object, TAB), PTR(object, 0x234c));', 'SERVICES->set_last_page(AT(object, TAB), PTR(object, 0x2348));'),
]
CONTROLS = [
    # Force Feedback
    ('force-master-store', '    D32(PART(page), 8) = on;', '    D32(PART(page), 0xc) = on;'),
    ('force-master-from', '    for (index = 1; index < 6; ++index) enable(page, s_force[index][0], (int32_t)on);', '    for (index = 2; index < 6; ++index) enable(page, s_force[index][0], (int32_t)on);'),
    ('force-box-state', '    D32(PART(page), s_force[index][1]) = D32(page, s_force[index][0] + 0xbc);', '    D32(PART(page), s_force[index][1]) = D32(page, s_force[index][0] + 0xb8);'),
    ('force-word', '{0x1380, 0x20}, {0x1448, 0x28}', '{0x1380, 0x20}, {0x1448, 0x2c}'),
    ('force-populate-master', '        SERVICES->set_checked(AT(page, s_force[index][0]), (int32_t)D32(PART(page), s_force[index][1]));\n    fs98_options_controls_force_master(page);',
     '        SERVICES->set_checked(AT(page, s_force[index][0]), (int32_t)D32(PART(page), s_force[index][1]));'),
    ('force-init-group', 'SERVICES->init_group(AT(page, 0x15d8), AT(page, 0x760));', 'SERVICES->init_group(AT(page, 0x15d8), AT(page, 0x220));'),
    # Sensitivities: the lists
    ('pairs-list', '{0x100cd, 0x100cf}, {0x100cb, 0x100d1}', '{0x100cd, 0x100cf}, {0x100cb, 0x100d0}'),
    ('bound-device', '            D32(PTR(device(page, list, D32(page, at_device)), 0xc), index * 8) != 0)', '            D32(PTR(device(page, list, D32(page, at_device)), 0xc), index * 8 + 4) != 0)'),
    ('bound-limit', '    if (k > 2) return 0;\n    count', '    if (k > 3) return 0;\n    count'),
    ('mouse-axis-keyboard', '    return bound(page, 0x2570, k, list != 0);', '    return bound(page, 0x2568, k, list != 0);'),
    ('mouse-axis-third', 'if (k == 2) return D32(WHOLE(page), 0x60) == 1 || D32(WHOLE(page), 0x70) == 1;', 'if (k == 2) return D32(WHOLE(page), 0x60) == 1;'),
    ('row-axis-flags', 'if (D32(WHOLE(page), (keyboard ? 0x98 : 0x60) + index * 0x10) == 0) continue;', 'if (D32(WHOLE(page), (keyboard ? 0x98 : 0x64) + index * 0x10) == 0) continue;'),
    ('row-axis-kind', '            if (binding[index * 2 + 1] != 2 || binding[index * 2] == 0) continue;\n            if (count == n) { D32(page, 0x2574) = index; return count; }',
     '            if (binding[index * 2] == 0) continue;\n            if (count == n) { D32(page, 0x2574) = index; return count; }'),
    ('row-axis-return', '            if (count == n) { D32(page, 0x2574) = index; return count; }', '            if (count == n) { D32(page, 0x2574) = index; return 0; }'),
    ('axis-row-bound', '        } while (k <= D32(page, chosen));', '        } while (k < D32(page, chosen));'),
    ('axis-row-final', '        return D32(WHOLE(page), flags + D32(page, 0x2578) * 0x10) ? row : 0;', '        return D32(WHOLE(page), flags + D32(page, chosen) * 0x10) ? row : 0;'),
    ('axis-row-joystick-final', '        return binding[at * 2] != 0 ? row : 0;', '        return binding[axis * 2] != 0 ? row : 0;'),
    ('axis-row-none', '        if (count == 0) return row;\n        if (row == -1) return 0;\n        return binding', '        if (count == 0) return 0;\n        if (row == -1) return 0;\n        return binding'),
    ('fill-devices-keyboard', '            if (D32(device(page, list, index), 0) == 0) KEYBOARD(page) = index;', '            if (D32(device(page, list, index), 0) == 1) KEYBOARD(page) = index;'),
    ('fill-devices-mouse', '    MOUSE(page) = index;\n}', '    MOUSE(page) = index + 1;\n}'),
    ('fill-devices-name', 'SERVICES->send_message(D32(page, 0x152c), LB_ADDSTRING_, 0, D32(WHOLE(page), 0x54));', 'SERVICES->send_message(D32(page, 0x152c), LB_ADDSTRING_, 0, D32(WHOLE(page), 0x58));'),
    ('fill-devices-count', '        } while (index < D32(WHOLE(page), list ? 0x48 : 0x38));', '        } while (index < D32(WHOLE(page), list ? 0x38 : 0x48));'),
    ('fill-axes-mouse-name', 'CB_ADDSTRING_, 0, D32(WHOLE(page), 0x58 + k * 0x10));', 'CB_ADDSTRING_, 0, D32(WHOLE(page), 0x5c + k * 0x10));'),
    ('fill-axes-mouse-flag', '            } else D32(WHOLE(page), 0x60 + k * 0x10) = 0;', '            }'),
    ('fill-axes-kind', '        if (kind == 1) {', '        if (kind != 0) {'),
    ('fill-axes-keyboard-name', 'D32(WHOLE(page), (list ? 0x94 : 0x90) + k * 0x10));', 'D32(WHOLE(page), 0x90 + k * 0x10));'),
    ('fill-axes-joystick-name', 'D32(PTR(WHOLE(page), list ? 0x44 : 0x34), index * 8));', 'D32(PTR(WHOLE(page), list ? 0x44 : 0x34), index * 8 + 4));'),
    ('fill-axes-count', '    SERVICES->send_message(D32(page, 0x152c), LB_GETCOUNT_, 0, 0);\n', ''),
    # the sliders
    ('show-mouse-word', 'W16(WHOLE(page), 0x64 + axis * 0x10));', 'W16(WHOLE(page), 0x66 + axis * 0x10));'),
    ('show-mouse-zone', 'SERVICES->set_scroll_pos(AT(page, 0x1db4), W16(WHOLE(page), 0x84));', 'SERVICES->set_scroll_pos(AT(page, 0x1db4), W16(WHOLE(page), 0x74));'),
    ('show-mouse-redraw', 'SERVICES->redraw_window(D32(page, 0x1dd4), 0, 0, RDW_);\n        for (index = 0; index < 4; ++index) enable(page, s_sliders_second[index], 0);', 'SERVICES->redraw_window(D32(page, 0x172c), 0, 0, RDW_);\n        for (index = 0; index < 4; ++index) enable(page, s_sliders_second[index], 0);'),
    ('redraw-flags', '#define RDW_ 0x105', '#define RDW_ 0x101'),
    ('show-keyboard-zone', '    SERVICES->set_scroll_pos(AT(page, 0x1db4), 1);', '    SERVICES->set_scroll_pos(AT(page, 0x1db4), 0);'),
    ('show-keyboard-from', '    for (index = 1; index < 4; ++index) enable(page, s_sliders_second[index], 0);', '    for (index = 2; index < 4; ++index) enable(page, s_sliders_second[index], 0);'),
    ('show-joystick-sign', '    if (scale < 0) { scale = -scale; SERVICES->set_checked(AT(page, 0x23a4), 1); }', '    if (scale <= 0) { scale = -scale; SERVICES->set_checked(AT(page, 0x23a4), 1); }'),
    ('show-joystick-zone', 'SERVICES->set_scroll_pos(AT(page, 0x1db4), (int32_t)settings_of(page, list)[1]);', 'SERVICES->set_scroll_pos(AT(page, 0x1db4), (int32_t)settings_of(page, list)[2]);'),
    ('show-joystick-list', '    uint32_t list = LIST(page), index;      /* which list: decided once */', '    uint32_t list = !LIST(page), index;      /* which list: decided once */'),
    ('settings-stride', 'D32(page, 0x2574) * 3;', 'D32(page, 0x2574) * 4;'),
    ('populate-joysticks', '    SERVICES->set_checked(AT(page, 0x11dc), (int32_t)D32(PART(page), 0xc));', '    SERVICES->set_checked(AT(page, 0x11dc), (int32_t)D32(PART(page), 8));'),
    ('populate-panel', '    enable(page, 0x12a4, D32(PART(page), 4) == 0);', '    enable(page, 0x12a4, D32(PART(page), 4) != 0);'),
    ('populate-cursel', '    SERVICES->send_message(D32(page, 0x152c), LB_SETCURSEL_, DEVICE(page), 0);', '    SERVICES->send_message(D32(page, 0x152c), LB_SETCURSEL_, 0, 0);'),
    ('populate-row', '    SERVICES->send_message(D32(page, 0x162c), CB_SETCURSEL_, D32(page, 0x2580), 0);\n    if', '    SERVICES->send_message(D32(page, 0x162c), CB_SETCURSEL_, 0, 0);\n    if'),
    ('populate-reverse', '        enable(page, 0x23a4, 1);\n        fs98_options_controls_show_joystick(page);', '        enable(page, 0x23a4, 0);\n        fs98_options_controls_show_joystick(page);'),
    ('populate-order', '    if (DEVICE(page) == MOUSE(page)) {\n        enable(page, 0x23a4, 0);\n        fs98_options_controls_show_mouse(page);\n    } else if (DEVICE(page) == KEYBOARD(page)) {\n        enable(page, 0x23a4, 0);\n        fs98_options_controls_show_keyboard(page);',
     '    if (DEVICE(page) == KEYBOARD(page)) {\n        enable(page, 0x23a4, 0);\n        fs98_options_controls_show_keyboard(page);\n    } else if (DEVICE(page) == MOUSE(page)) {\n        enable(page, 0x23a4, 0);\n        fs98_options_controls_show_mouse(page);'),
    # the handlers
    ('reset-fill', '    if (reset == 0 || reset == 0xcdcdcdcd) {', '    if (reset == 0) {'),
    ('reset-keyboard-mode', '((fs98_options_reset_fn)(uintptr_t)reset)(WHOLE(page), 0, chosen);', '((fs98_options_reset_fn)(uintptr_t)reset)(WHOLE(page), 1, chosen);'),
    ('reset-joystick', '((fs98_options_reset_fn)(uintptr_t)reset)(WHOLE(page), 1, chosen - 1);', '((fs98_options_reset_fn)(uintptr_t)reset)(WHOLE(page), 1, chosen);'),
    ('reset-text', '"Bad m_pliveInfo->reset_defaults in OnBnResetDefaults", 0, 0);', '"Bad m_pliveInfo->reset_defaults in OnBnResetDefaults", 0, 1);'),
    ('axis-row-store', '    D32(page, 0x2580) = fs98_options_controls_row_axis(page, row);', '    fs98_options_controls_row_axis(page, row);'),
    ('device-clear', '    else if (DEVICE(page) == KEYBOARD(page)) { D32(page, 0x2574) = 0; D32(page, 0x257c) = 0; }', '    else if (DEVICE(page) == KEYBOARD(page)) { D32(page, 0x2574) = 0; D32(page, 0x2578) = 0; }'),
    ('device-row', '    row = fs98_options_controls_row_axis(page, 0);', '    row = fs98_options_controls_row_axis(page, 1);'),
    ('scale-mouse-word', '        W16(WHOLE(page), 0x64 + (D32(page, 0x257c) << 4)) = (uint16_t)position;\n    } else if (DEVICE(page) == KEYBOARD(page)) {\n        position = SERVICES->get_scroll_pos(AT(page, 0x170c));',
     '        W16(WHOLE(page), 0x64 + (D32(page, 0x2578) << 4)) = (uint16_t)position;\n    } else if (DEVICE(page) == KEYBOARD(page)) {\n        position = SERVICES->get_scroll_pos(AT(page, 0x170c));'),
    ('scale-reverse', '        if (reversed) settings_of(page, list)[0] = (uint32_t)-(int32_t)settings_of(page, list)[0];', ''),
    ('scale-reversed-late', '    uint32_t reversed = D32(page, 0x2460);\n    int32_t position;\n    if (DEVICE(page) == MOUSE(page)) {\n        position = SERVICES->get_scroll_pos(AT(page, 0x170c));',
     '    uint32_t reversed;\n    int32_t position;\n    if (DEVICE(page) == MOUSE(page)) {\n        position = SERVICES->get_scroll_pos(AT(page, 0x170c));'),
    ('zone-joystick', '        settings_of(page, list)[1] = (uint32_t)position;', '        settings_of(page, list)[0] = (uint32_t)position;'),
    ('zone-keyboard', '        position = SERVICES->get_scroll_pos(AT(page, 0x1db4));\n        W16(WHOLE(page), 0x9c', '        position = SERVICES->get_scroll_pos(AT(page, 0x170c));\n        W16(WHOLE(page), 0x9c'),
    ('joysticks-word', '{ D32(PART(page), 0xc) = D32(page, 0x1298); }', '{ D32(PART(page), 0xc) = D32(page, 0x1294); }'),
    ('calibrate-fill', '    if (recount == 0 || recount == 0xcdcdcdcd) {', '    if (recount == 0) {'),
    ('calibrate-cancelled', 'if (applet && applet(D32(page, 0x20)) != 2) {', 'if (applet && applet(D32(page, 0x20)) != 1) {'),
    ('calibrate-window', 'if (applet && applet(D32(page, 0x20)) != 2) {', 'if (applet && applet(D32(page, 0x24)) != 2) {'),
    ('calibrate-free', '    SERVICES->free_library(library);\n}', '}'),
    ('calibrate-none', '            D32(PART(page), 4) = 1;\n            enable(page, 0x11dc, 0);', '            D32(PART(page), 4) = 0;\n            enable(page, 0x11dc, 0);'),
    ('calibrate-populate', '        fs98_options_controls_sensitivity_populate(page);\n    }\n    SERVICES->free_library(library);', '    }\n    SERVICES->free_library(library);'),
    ('caption-strings', 'SERVICES->string_load(text, LIST(page) ? 0xf768 : 0xf767);', 'SERVICES->string_load(text, LIST(page) ? 0xf767 : 0xf768);'),
    ('changed-result', '    caption_cleanup(&state.frame);\n    fs98_options_unwind_leave(&state.frame);\n    return 0;', '    caption_cleanup(&state.frame);\n    fs98_options_unwind_leave(&state.frame);\n    return 1;'),
    ('changed-row', '    D32(page, 0x2580) = (uint32_t)row;\n    SERVICES->send_message(D32(page, 0x162c), CB_SETCURSEL_, (uint32_t)row, 0);', '    SERVICES->send_message(D32(page, 0x162c), CB_SETCURSEL_, (uint32_t)row, 0);'),
    ('init-range', 'SERVICES->set_scroll_range(AT(page, 0x170c), 1, 0x7f);', 'SERVICES->set_scroll_range(AT(page, 0x170c), 0, 0x7f);'),
    ('init-zeroes', '    D32(page, 0x257c) = 0; D32(page, 0x2580) = 0;', '    D32(page, 0x2580) = 0;'),
    ('init-joystickless', '    enable(page, 0x11dc, joystickless == 0);', '    enable(page, 0x11dc, joystickless != 0);'),
    ('init-list-label', 'SERVICES->init_list(AT(page, 0x150c), AT(page, 0x450), AT(page, 0x1454));', 'SERVICES->init_list(AT(page, 0x150c), AT(page, 0x450), AT(page, 0x1554));'),
    ('init-zone-labels', 'static const uint32_t zone_labels[] = {0x1cfc, 0x22ec, 0x2234};', 'static const uint32_t zone_labels[] = {0x1cfc, 0x2234, 0x22ec};'),
    # the dialog
    ('controls-cancel-state', '    D32(object, 0x2174) = 2;', '    D32(object, 0x2174) = 1;'),
    ('controls-accept-check', 'if (fs98_options_no_error(object) == 0 || fs98_options_controls_error(object) == 0) {', 'if (fs98_options_check(object) == 0 || fs98_options_controls_error(object) == 0) {'),
    ('controls-accept-focus', 'SERVICES->set_focus(PTR(object, 0x2170));', 'SERVICES->set_focus(PTR(object, 0x216c));'),
    ('controls-attach-part', 'static const uint32_t parts[] = {0xc, 0x24, 0xc0};', 'static const uint32_t parts[] = {0xc, 0x28, 0xc0};'),
    ('controls-attach-ok', '    PTR(object, 0x2170) = ok;', '    PTR(object, 0x2170) = cancel;'),
    ('controls-init-frame', 'object, 0x150, 0x1d, 0x47, 0x1c5, 0x136,', 'object, 0x150, 0x1d, 0x47, 0x1a8, 0x121,'),
    ('controls-init-title', '{0xf764, 0x24, 0x2168}', '{0xf764, 0x28, 0x2168}'),
    ('controls-init-page', '    new_page(object, 0x1b64, fs98_options_controls_keys_construct, 0x2168);', '    new_page(object, 0x1b60, fs98_options_controls_keys_construct, 0x2168);'),
    ('controls-close-tab', '    ((void (TC *)(void *))PTR(PTR(object, TAB), 0xc4))(AT(object, TAB));\n    SERVICES->close(object);', '    SERVICES->close(object);'),
]
KEYS = [
    ('keys-top-bar', 'SERVICES->set_scroll_pos_window(D32(page, 0x1a2c), SB_CTL_, top, 1);', 'SERVICES->set_scroll_pos_window(D32(page, 0x1a2c), SB_CTL_, top, 0);'),
    ('keys-top-list', '    message(page, STICK, LB_SETTOPINDEX_, (uint32_t)top, 0);\n', ''),
    ('joystick-many', '    if (D32(LIST(page), 8) > 2) {\n        struct text_unwind state;', '    if (D32(LIST(page), 8) > 1) {\n        struct text_unwind state;'),
    ('joystick-format', 'SERVICES->string_format(&text, 0xf76d, joystick);', 'SERVICES->string_format(&text, 0xf76e, joystick);'),
    ('joystick-store', '    JOYSTICK(page) = joystick;\n    message(page, STICK, LB_RESETCONTENT_', '    message(page, STICK, LB_RESETCONTENT_'),
    ('joystick-few', '    if (D32(LIST(page), 8) <= 1) return;\n    for', '    if (D32(LIST(page), 8) == 0) return;\n    for'),
    ('joystick-name', 'SERVICES->host_joystick_name(bindings_of(page, JOYSTICK(page))[index * 2], name, 0x32);', 'SERVICES->host_joystick_name(bindings_of(page, JOYSTICK(page))[index * 2 + 1], name, 0x32);'),
    ('joystick-kind', '        if (binding[1] != 2 && binding[0] != 0) {', '        if (binding[0] != 0) {'),
    ('joystick-flags', '(int32_t)settings_of(page, JOYSTICK(page))[index * 3 + 2]);', '(int32_t)settings_of(page, JOYSTICK(page))[index * 3 + 1]);'),
    ('joystick-sync', '        message(page, CHECKS, LB_SETCURSEL_, (uint32_t)message(page, COMMANDS, LB_GETCURSEL_, 0, 0), 0);\n', ''),
    ('populate-keyname', 'SERVICES->host_key_name(bindings_of(page, 0)[index * 2], name, 0x32);', 'SERVICES->host_key_name(bindings_of(page, 1)[index * 2], name, 0x32);'),
    ('populate-range', '(int32_t)D32(LIST(page), 0) - 1, 1);', '(int32_t)D32(LIST(page), 0), 1);'),
    ('populate-stick-range', '1, (int32_t)D32(LIST(page), 8) - 1, 1);', '0, (int32_t)D32(LIST(page), 8) - 1, 1);'),
    ('populate-disable', '        enable(page, 0x19bc, 0);\n', ''),
    ('populate-commands-off', '    enable(page, 0x18e4, 0);\n', ''),
    ('choose-radio', '    if (D32(page, radio) != (uint32_t)data) return;', '    if (D32(page, radio) == (uint32_t)data) return;'),
    ('choose-save', 'void TC fs98_options_keys_flight(void *page) { choose_list(page, 0x1428, 0xc, 0x1b5c, 0x1b58, 0); }', 'void TC fs98_options_keys_flight(void *page) { choose_list(page, 0x1428, 0xc, 0x1b58, 0x1b58, 0); }'),
    ('choose-part', 'void TC fs98_options_keys_slew(void *page) { choose_list(page, 0x151c, 0x1c, 0x1b58, 0x1b5c, 1); }', 'void TC fs98_options_keys_slew(void *page) { choose_list(page, 0x151c, 0xc, 0x1b58, 0x1b5c, 1); }'),
    ('choose-list-word', '    D32(PART(page), 4) = list;', '    D32(PART(page), 8) = list;'),
    ('vertical-bar', '    if (bar != AT(page, 0x1a0c)) return;', '    if (bar == AT(page, 0x1a4c)) return;'),
    ('vertical-none', '    if (top == -1) return;', '    if (top < -1) return;'),
    ('vertical-page', '        if (code == 2) top -= (rect.bottom - rect.top) / height;', '        if (code == 2) top -= (rect.bottom - rect.top) / height + 1;'),
    ('vertical-bottom', '    case 7: top = message(page, COMMANDS, LB_GETCOUNT_, 0, 0) - 1; break;', '    case 7: top = message(page, COMMANDS, LB_GETCOUNT_, 0, 0); break;'),
    ('vertical-clamp', '    if (top >= message(page, COMMANDS, LB_GETCOUNT_, 0, 0))', '    if (top > message(page, COMMANDS, LB_GETCOUNT_, 0, 0))'),
    ('horizontal-page', '    case 2: current += -1 - (high - low) / 4; break;', '    case 2: current += -(high - low) / 4; break;'),
    ('horizontal-shift', '    case 3: current += (high - low) / 4 + 1; break;', '    case 3: current += (high - low) >> 2; break;'),
    ('horizontal-clamp', '    if (current > high) current = high;', '    if (current >= high) current = high - 1;'),
    ('follow-top', '    fs98_options_keys_top(page, message(page, from, LB_GETTOPINDEX_, 0, 0));', '    fs98_options_keys_top(page, message(page, a, LB_GETTOPINDEX_, 0, 0));'),
    ('key-kind', '    if (bindings_of(page, 0)[row * 2 + 1] == 0) {', '    if (bindings_of(page, 0)[row * 2 + 1] != 2) {'),
    ('key-clear-enable', '        enable(page, 0x17e8, bindings_of(page, 0)[row * 2] != 0);', '        enable(page, 0x17e8, 1);'),
    ('key-chosen', '    enable(page, 0x16ec, 1);\n    CHOSEN(page) = 0;', '    enable(page, 0x16ec, 1);'),
    ('stick-chosen', '    CHOSEN(page) = JOYSTICK(page);\n    enable(page, 0x17e8,', '    enable(page, 0x17e8,'),
    ('check-word', '    settings_of(page, CHOSEN(page))[row * 3 + 2] = (uint32_t)check;', '    settings_of(page, CHOSEN(page))[row * 3 + 1] = (uint32_t)check;'),
    ('clear-binding', '    bindings_of(page, CHOSEN(page))[row * 2] = 0;\n}', '}'),
    ('clear-checks', '        SERVICES->check_list_set_check(AT(page, 0x19bc), row, -1);\n    }\n    bindings_of', '    }\n    bindings_of'),
    ('capture-screen', '    SERVICES->screen_to_client(D32(page, 0x20), &rect.right);', '    SERVICES->screen_to_client(D32(page, window), &rect.right);'),
    ('capture-show', '    SERVICES->show_window(AT(page, control), 5);', '    SERVICES->show_window(AT(page, control), 1);'),
    ('assign-key-kind', '    if (bindings_of(page, 0)[row * 2 + 1] != 0) return;', '    if (bindings_of(page, 0)[row * 2] != 0) return;'),
    ('assign-key-clear', '    SERVICES->hot_key_set(AT(page, 0x1a8c), 0);', '    SERVICES->hot_key_set(AT(page, 0x1a8c), 1);'),
    ('assign-stick-sense', '    if (kind == 2) sense = 1;', '    if (kind == 2) sense = 2;'),
    ('assign-stick-id', 'SERVICES->hot_joy_set(AT(page, 0x1af0), chosen - 1, sense);', 'SERVICES->hot_joy_set(AT(page, 0x1af0), chosen, sense);'),
    ('assign-stick-update', '    SERVICES->update_window(D32(page, 0x1b10));\n', ''),
    ('ask-answer', '    return block[3] == 2;', '    return block[3] != 0;'),
    ('ask-kind', 'block[2] = 6; block[3] = 0; block[4] = 1;', 'block[2] = 4; block[3] = 0; block[4] = 1;'),
    ('ask-order', 'SERVICES->format_two(text, format, binding, (const char *)(uintptr_t)command);', 'SERVICES->format_two(text, format, (const char *)(uintptr_t)command, binding);'),
    ('key-captured-self', '        if (index == (uint32_t)row) continue;\n        if (bindings_of(page, 0)', '        if (bindings_of(page, 0)'),
    ('key-captured-no', '            goto refresh;', '            continue;'),
    ('key-captured-store', '    bindings_of(page, 0)[row * 2] = (uint32_t)SERVICES->hot_key_get(AT(page, 0x1a8c));\nrefresh:', 'refresh:'),
    ('key-captured-focus', '    SERVICES->set_focus(AT(page, 0x192c));', '    SERVICES->set_focus(AT(page, 0x18e4));'),
    ('key-captured-string', 'SERVICES->string_load(&text, 0xf769);', 'SERVICES->string_load(&text, 0xf76a);'),
    ('stick-captured-none', '    if (SERVICES->hot_joy_get(hot) == 0) goto tail;', ''),
    ('stick-captured-same', '        if (bindings_of(page, CHOSEN(page))[row * 2] == SERVICES->hot_joy_get(hot)) goto tail;\n', ''),
    ('stick-captured-kind', 'if (bindings_of(page, CHOSEN(page))[row * 2] != 0 && bindings_of(page, CHOSEN(page))[row * 2 + 1] != 2) {', 'if (bindings_of(page, CHOSEN(page))[row * 2] != 0) {'),
    ('stick-captured-scale', '        settings_of(page, CHOSEN(page))[row * 3] = 0x64;', '        settings_of(page, CHOSEN(page))[row * 3] = 0x24;'),
    ('stick-captured-zone', '        settings_of(page, CHOSEN(page))[row * 3 + 1] = 0x24;', ''),
    ('stick-captured-other-check', '        SERVICES->check_list_enable(AT(page, 0x19bc), (int32_t)index, 0);\n        SERVICES->check_list_set_check(AT(page, 0x19bc), (int32_t)index, -1);\n        text_cleanup',
     '        text_cleanup'),
    ('reset-kind', 'D32(device_of(page, CHOSEN(page)), 0) == 0 ? 0xf76b : 0xf76c);', 'D32(device_of(page, 0), 0) == 0 ? 0xf76b : 0xf76c);'),
    ('reset-yes', '    if (block[3] == 0x40) {', '    if (block[3] != 0) {'),
    ('reset-args', '(WHOLE(page), fs98_handle(LIST(page)), CHOSEN(page));', '(WHOLE(page), fs98_handle(LIST(page)), JOYSTICK(page));'),
    ('reset-populate', '        fs98_options_keys_populate(page);\n    }\n    text_cleanup', '    }\n    text_cleanup'),
    ('changed-result', '    buttons_off(page);\n    return 0;', '    buttons_off(page);\n    return 1;'),
    ('init-joystick', '    JOYSTICK(page) = 1;', '    JOYSTICK(page) = 0;'),
    ('init-list', '    PTR(page, 0x1b54) = PART(page) + 0xc;', '    PTR(page, 0x1b54) = PART(page) + 0x1c;'),
    ('init-radio', '    SERVICES->set_radio(AT(page, 0x1408), 1);', '    SERVICES->set_radio(AT(page, 0x14fc), 1);'),
    ('init-radio-bitmap', 'radio, AT(page, 0x4c0), 0x134, PTR(page, 0x10fc)', 'radio, AT(page, 0x4c0), 0x139, PTR(page, 0x10fc)'),
    ('init-list-label', 'SERVICES->init_list(AT(page, 0x18e4), AT(page, 0x450), AT(page, 0x11e0));', 'SERVICES->init_list(AT(page, 0x18e4), AT(page, 0x450), 0);'),
    ('init-hot-style', 'SERVICES->hot_key_create(AT(page, 0x1a8c), 0x40800000, &empty, page, 0x1242);', 'SERVICES->hot_key_create(AT(page, 0x1a8c), 0x50800000, &empty, page, 0x1242);'),
    ('init-hot-id', 'SERVICES->hot_joy_create(AT(page, 0x1af0), 0x40800000, &empty, page, 0x1243);', 'SERVICES->hot_joy_create(AT(page, 0x1af0), 0x40800000, &empty, page, 0x1242);'),
]
UNWIND = [
    ('keys-text-unwind', 'keys', '    if (state->live) { state->live = 0; SERVICES->string_destroy(state->text); }', '    (void)state;'),
    ('controls-caption-unwind', 'controls', '    if (state->live) { state->live = 0; SERVICES->string_destroy(state->caption); }', '    (void)state;'),
    ('scroll-unwind-destructor', 'objects', 'control->destructor == SPIN_DESTROY ? SPIN_UNWIND : SCROLL_UNWIND);', 'control->destructor == SPIN_DESTROY ? SPIN_UNWIND : SCROLL_DESTROY);'),
    ('prefs-page-unwind', 'prefs', '    if (state->live) { state->live = 0; fs98_options_dialog_delete(state->page); }', '    (void)state;'),
    ('new-page-store-early', 'display', '    state.live = 0;\n    fs98_options_unwind_leave(&state.frame);\n    PTR(object, at) = page;\n    SERVICES->page_init(page, 9);',
     '    state.live = 0;\n    fs98_options_unwind_leave(&state.frame);\n    SERVICES->page_init(page, 9);\n    PTR(object, at) = page;'),
    ('display-page-unwind', 'display', '    if (state->live) { state->live = 0; fs98_options_dialog_delete(state->page); }', '    (void)state;'),
    ('select-live-late', 'demo', '    SERVICES->string_construct(&text);\n    state.live = 1;\n    pick',
     '    SERVICES->string_construct(&text);\n    pick'),
    ('replay-validate-unwind', 'replay', "    if (state->live) { state->live = 0; SERVICES->string_destroy(state->text); }", "    (void)state;"),
    ('spin-unwind-destructor', 'objects', 'control->destructor == SPIN_DESTROY ? SPIN_UNWIND : SCROLL_UNWIND);', 'control->destructor == SPIN_DESTROY ? SPIN_DESTROY : SCROLL_UNWIND);'),
    ('destructor-unwind-direct', 'objects', '    ((struct fs98_options_object_unwind *)(void *)frame)->direct = 0;\n', ''),
    ('spin-vtable-construct', 'objects', 'control->destructor == SCROLL_DESTROY ? s_scroll_vtable : s_spin_vtable;', 'control->destructor == SCROLL_DESTROY ? s_scroll_vtable : 0;'),
    ('scroll-vtable-construct', 'objects', 'control->destructor == SCROLL_DESTROY ? s_scroll_vtable : s_spin_vtable;', 'control->destructor == SCROLL_DESTROY ? 0 : s_spin_vtable;'),
    ('analysis-title-unwind', 'analysis', "    if (state->live) { state->live = 0; SERVICES->string_destroy(state->title); }", "    (void)state;"),
    ('scale-unwind-caption', 'graphs', "    if (state->live > 1) { state->live = 1; SERVICES->string_destroy(state->caption); }\n    if (state->live > 0) { state->live = 0; SERVICES->string_destroy(state->unused); }", "    if (state->live > 0) { state->live = 0; SERVICES->string_destroy(state->unused); }"),
    ('paint-unwind', 'graphs', "    if (state->live) { state->live = 0; SERVICES->paint_destroy(state->dc); }", "    (void)state;"),
    ('show-unwind-line', 'book', "    if (state->live) { state->live = 0; SERVICES->string_destroy(state->line); }", "    (void)state;"),
    ('book-list-vtable', 'objects', '            PTR((uint8_t *)object + control->offset, 0) = s_list_vtable;', '            (void)0;'),
    ('entry-error-unwind-second', 'logbook', '    SERVICES->string_construct(&second);\n    state.live = 2;', '    SERVICES->string_construct(&second);\n    state.live = 1;'),
    ('add-constructor-string', 'objects', '    if (kind == FS98_OPTIONS_ADD_LOGBOOK) s_services->string_assign', '    if (kind == 99) s_services->string_assign'),
    ('notify-unwind', 'videos', "    if (state->live) { state->live = 0; SERVICES->notify_free(state->notify); }", "    (void)state;"),
    ('notify-unwind-free', 'videos', "SERVICES->notify_free(state->notify); }", "SERVICES->ui_delete(state->notify); }"),
    ('save-constructor-name', 'objects', '    if (kind == FS98_OPTIONS_SAVE_VIDEO) s_services->copy_text', '    if (kind == 99) s_services->copy_text'),
    ('video-constructor-notify', 'objects', '    if (kind == FS98_OPTIONS_FLIGHT_VIDEO) D32(object, 0x10dc) = 0;', '    (void)0;'),
    ('constructor-vtable-early', 'objects', '    state.base = 1;\n    while', '    state.base = 1;\n    PTR(object, 0) = s_vtables[kind];\n    while'),
    ('constructor-unwind-base', 'objects', '    state.base = 1;', '    state.base = 0;'),
    ('cleanup-order', 'objects', '&state->class_info->controls[--state->constructed];',
     '&state->class_info->controls[state->class_info->count - state->constructed--];'),
    ('factory-unwind-allocator', 'objects', 'dialog_delete(state->object)', 'ui_delete(state->object)'),
    ('factory-unwind-live', 'objects', '        state.live = 0;\n        D32(object, 0x80)', '        D32(object, 0x80)'),
]


# bin/ paths a worker copies (BREAK_JOBS): the harness's directory without its prefix (a worker has its own copy of
# the runner's prefix); the mutants' files are the break's own artifacts.
POOL_BIN = ['options-diff']
POOL_SKIP = ['options-diff/wineprefix']
PREREQ = ['bin/options-diff/optionseventsdiff.exe', 'tools/difftest/optionseventsdiff.c']
DIRECTORY = Path('bin/options-diff/breaks')
COUNT = 200


def artifacts(entry):
    # the exe is unlinked before every build: a deletion whenever it is absent afterwards, as in the serial run
    return [str(DIRECTORY / f'{entry[0]}.c'), (str(DIRECTORY / f'{entry[0]}.exe'), True), str(DIRECTORY / f'{entry[0]}.log')]


def wine_env(w):
    return {**w.env, **{k: v for k, v in (('WINEARCH', 'win32'), ('WINEDEBUG', '-all')) if k not in w.env}}


def start_server(w):
    """One server across the mutants' builds, in the worker's prefix (run_optionsdiff.sh does it for the serial run)."""
    if w.pooled:
        subprocess.run(['wineserver', '-p60'], env=wine_env(w), cwd=w.root, check=True)


def one(entry, w):
    """One break rooted at w.root -> (1 if caught else 0, text)."""
    name, unit, mode, before, after = entry
    rec = dict(name=name, unit=unit, build_exit=None, exit=None, summary=None, differ=None)
    w.rec = rec
    root = Path(w.root)
    (root / DIRECTORY).mkdir(parents=True, exist_ok=True)
    source = DIRECTORY / f'{name}.c'
    executable = DIRECTORY / f'{name}.exe'
    (root / source).write_text(mutated(root, name, unit, before, after))
    (root / executable).unlink(missing_ok=True)
    build = subprocess.run(compile_argv(unit, name, executable, source), text=True, capture_output=True, cwd=w.root)
    rec['build_exit'] = build.returncode
    if build.returncode:
        return 0, f'{name}: BUILD FAILED (not counted)\n{build.stderr}\n'
    scenarios = str(COUNT if mode == 'normal' else max(100, COUNT // 10))
    try:
        run = subprocess.run(['wine', str(executable), scenarios, '0x5f1a6c2d', mode],
                             text=True, errors='replace', capture_output=True, timeout=300, cwd=w.root, env=wine_env(w))
    except subprocess.TimeoutExpired:
        if w.pooled:    # the worker's own wine; the serial run leaves it, as before
            w.kill_hang()
            start_server(w)
        return 0, f'{name}: TIMEOUT (not counted)\n'
    output = run.stdout + run.stderr
    (root / DIRECTORY / f'{name}.log').write_text(output)
    rec.update(exit=run.returncode, summary=(output.splitlines() or [None])[-1], differ=break_pool.first_differ(output))
    if bv.lane('options').caught(run.returncode, run.stdout, run.stderr):
        return 1, f'{name}: caught\n'
    return 0, f'{name}: NOT CAUGHT (exit {run.returncode})\n{output[-600:]}\n'


def mutated(root, name, unit, before, after):
    """The unit's source with the break's one anchor replaced (shared by the wine run and --build-only)."""
    original = (Path(root) / f'src/options/options_{unit}.c').read_text()
    if original.count(before) != 1:
        raise ValueError(f'{name}: the anchor occurs {original.count(before)} times')
    return original.replace(before, after, 1)


def compile_argv(unit, name, executable, source):
    others = [f'src/options/options_{u}.c' for u in UNITS if u != unit]
    return [
        'i686-w64-mingw32-gcc', *module_flags.FLAGS, '-std=c99', '-O2', '-Wall', '-Wextra', '-Wno-unused', '-Isrc/options', '-Iinclude', '-o', str(executable),
        'tools/difftest/optionseventsdiff.c', str(source), *others, '-lntdll']


def all_breaks():
    breaks = [(name, 'events', 'normal', before, after) for name, before, after in EVENTS]
    breaks += [(name, 'objects', 'normal', before, after) for name, before, after in OBJECTS]
    breaks += [(name, 'video', 'normal', before, after) for name, before, after in VIDEO]
    breaks += [(name, 'videos', 'normal', before, after) for name, before, after in VIDEOS]
    breaks += [(name, 'logbook', 'normal', before, after) for name, before, after in LOGBOOK]
    breaks += [(name, 'book', 'normal', before, after) for name, before, after in BOOK]
    breaks += [(name, 'graphs', 'normal', before, after) for name, before, after in GRAPHS]
    breaks += [(name, 'analysis', 'normal', before, after) for name, before, after in ANALYSIS]
    breaks += [(name, 'replay', 'normal', before, after) for name, before, after in REPLAY]
    breaks += [(name, 'demo', 'normal', before, after) for name, before, after in DEMO]
    breaks += [(name, 'display', 'normal', before, after) for name, before, after in DISPLAY]
    breaks += [(name, 'prefs', 'normal', before, after) for name, before, after in PREFS]
    breaks += [(name, 'controls', 'normal', before, after) for name, before, after in CONTROLS]
    breaks += [(name, 'keys', 'normal', before, after) for name, before, after in KEYS]
    breaks += [(name, unit, 'unwind', before, after) for name, unit, before, after in UNWIND]
    return breaks


def options_case(unit_list, name, unit, before, after):
    """Case id <list>.<name>, list being the unit's list (or unwind); builds <name>.exe from <name>.c and the 14 units."""
    def builds(work):
        return [compile_argv(unit, name, work / f'{name}.exe', work / f'{name}.c')]
    return bo.Case(f'{unit_list}.{name}', lambda: {f'{name}.c': mutated('.', name, unit, before, after)}, builds, [f'{name}.exe'])


def build_only(argv):
    cases = [options_case('unwind' if mode == 'unwind' else unit, name, unit, before, after) for name, unit, mode, before, after in all_breaks()]
    return bo.build_only(argv, lambda: (cases, None), lambda: [case.id for case in cases])


def main():
    sel = break_select.Sel('options_breaks.py', '[COUNT [NAME...]] | --build-only DIR [CASE...]')
    tail = sel.build_only_tail()
    if tail is not None:
        return build_only(tail)
    count = sel.number_first(200)
    global COUNT
    COUNT = count
    breaks = all_breaks()
    only = set(sel.resolve([b[0] for b in breaks], final=False))
    if not sel.args:
        only = {b[0] for b in breaks}
    breaks = [b for b in breaks if b[0] in only]
    sel.done(['%s.%s' % ('unwind' if mode == 'unwind' else unit, name) for name, unit, mode, _, _ in breaks])   # as --build-only names them
    if count < 100:
        raise ValueError('use at least 100 scenarios')
    DIRECTORY.mkdir(parents=True, exist_ok=True)
    results = break_pool.go('options', breaks, one, artifacts=artifacts, pool_bin=POOL_BIN, skip=POOL_SKIP,
                            prereq=PREREQ, prepare=start_server)
    caught = sum(results)
    print(f'Options breaks: {caught}/{len(breaks)} caught', flush=True)
    return 0 if caught == len(breaks) else 1


if __name__ == '__main__':
    sys.exit(main())
