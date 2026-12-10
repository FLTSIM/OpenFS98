import json,re,collections,glob,sys
S=sys.argv[1]
free=json.load(open(S+'/free.json')); pay=json.load(open(S+'/pay.json'))
rows=[json.loads(l) for f in glob.glob(S+'/payware/found.jsonl') for l in open(f)]
paths=collections.defaultdict(set)
for r in rows: paths[r['sha']].add('/'.join(r['chain']))
FS2K=re.compile(r'(?i)fs ?2000|fs2k|fs2002|cfs2|fs2004'); FS98=re.compile(r'(?i)fs ?98|fs6|fltsim98')
MS={'module3','module13','module14','module15','module16','module18','module21','module22','module25','module28','module35','module37','module39','module44','module45'}
def target(sha,v):
    if v['kind'] in MS: return 'microsoft'
    if set(v.get('imps',{})) & {'FSRES.DLL','IMGUI.DLL','UTIL.DLL'}: return 'fs2000'
    ps=paths[sha]
    if any(FS2K.search(p) for p in ps) and not any(FS98.search(p) for p in ps): return 'fs2000'
    return 'fs98'
tgt={s:target(s,v) for s,v in pay.items() if s not in free and 'imps' in v}
print('new binaries by target:',collections.Counter(tgt.values()))
fs98={s:pay[s] for s,t in tgt.items() if t=='fs98'}
print('FS98 third-party:',collections.Counter('gauge' if v['kind'] in ('gau','other') else 'mdl' if v['kind'] in ('mdl','module31') else 'module' for v in fs98.values()))
# per product
pp=collections.defaultdict(lambda: collections.Counter())
for s,v in fs98.items():
    for p in v['products']: pp[p]['mdl' if v['kind'] in ('mdl','module31') else 'gau']+=1
print('\nper product (FS98-targeted, unique to payware): gauges / MDLs')
for p,c in sorted(pp.items(), key=lambda kv:-sum(kv[1].values())): print(f"  {c['gau']:5} {c['mdl']:5}  {p}")
F={ 'draws with GDI': lambda i: 'GDI32.DLL' in i,
    'GetDC on a window': lambda i: 'GetDC' in i.get('USER32.DLL',[]),
    'finds FS98 windows (FindWindow*/GetActiveWindow/GetWindow/EnumWindows)': lambda i: bool(set(i.get('USER32.DLL',[]))&{'FindWindowA','FindWindowExA','GetWindow','EnumWindows'}),
    'subclasses a window (SetWindowLongA/CallWindowProcA)': lambda i: bool(set(i.get('USER32.DLL',[]))&{'SetWindowLongA','CallWindowProcA'}),
    'edits FS98 menus': lambda i: bool(set(i.get('USER32.DLL',[]))&{'AppendMenuA','InsertMenuItemA','GetMenu','DrawMenuBar'}),
    'own dialogs or message loop': lambda i: bool(set(i.get('USER32.DLL',[]))&{'DialogBoxParamA','CreateDialogParamA','PeekMessageA','DispatchMessageA'}),
    'timers': lambda i: 'SetTimer' in i.get('USER32.DLL',[]),
    'named shared memory': lambda i: 'OpenFileMappingA' in i.get('KERNEL32.DLL',[]) or 'CreateFileMappingA' in i.get('KERNEL32.DLL',[]),
    'DirectSound': lambda i: 'DSOUND.DLL' in i,
    'registry': lambda i: 'ADVAPI32.DLL' in i,
    'threads/events': lambda i: bool(set(i.get('KERNEL32.DLL',[]))&{'CreateThread','CreateEventA','WaitForSingleObject'}),
    'starts processes / ShellExecute': lambda i: 'CreateProcessA' in i.get('KERNEL32.DLL',[]) or 'SHELL32.DLL' in i,
    'VirtualProtect (patches code?)': lambda i: 'VirtualProtect' in i.get('KERNEL32.DLL',[]),
    'exception filters / IsBad*Ptr': lambda i: bool(set(i.get('KERNEL32.DLL',[]))&{'SetUnhandledExceptionFilter','IsBadReadPtr','IsBadWritePtr','IsBadCodePtr'}),
    'file search (FindFirstFile)': lambda i: 'FindFirstFileA' in i.get('KERNEL32.DLL',[]),
    'INI files': lambda i: bool(set(i.get('KERNEL32.DLL',[]))&{'GetPrivateProfileIntA','GetPrivateProfileStringA','WritePrivateProfileStringA'}),
    'printing': lambda i: 'StartPage' in i.get('GDI32.DLL',[]),
    'console': lambda i: 'AllocConsole' in i.get('KERNEL32.DLL',[]),
    'MFC42': lambda i: 'MFC42.DLL' in i,
    'MSVCRT40.DLL': lambda i: 'MSVCRT40.DLL' in i,
    'MSVCRT.DLL': lambda i: 'MSVCRT.DLL' in i,
}
print('\nfeature: FS98 payware binaries (of %d) / freeware (of %d)'%(len(fs98),len(free)))
for n,f in F.items():
    a=[s for s,v in fs98.items() if f(v['imps'])]; b=sum(f(v['imps']) for v in free.values())
    prods=collections.Counter(p for s in a for p in fs98[s]['products'])
    print(f'  {len(a):5} / {b:3}  {n}   [{", ".join(f"{p[:22]} {c}" for p,c in prods.most_common(4))}]')
json.dump(tgt,open(S+'/target.json','w'))
