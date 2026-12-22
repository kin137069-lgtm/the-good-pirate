#!/usr/bin/env python3
"""Generate import-thunk dispatch from AC4BFSP.exe PE import table (phase 3;
phase 4B wires implemented KERNEL32 shims).
Outputs src/runtime/imports.h/.c and build/imports.json (IAT VA -> dll/name)
for the lifter's call-through-IAT detection. Imports whose name is declared
in src/runtime/kernel32.h (ac4_k32_<Name>) dispatch to that shim; every
other import keeps a log+abort stub - never silently fake success.
Local/private only."""
import json, os, struct, collections, re
ROOT = os.path.join(os.path.dirname(__file__), '..', '..')
EXE = os.path.join(ROOT, 'game', "Assassin's Creed IV Black Flag", 'AC4BFSP.exe')

def parse_imports(path):
    d = open(path,'rb').read()
    pe = struct.unpack_from('<I', d, 0x3c)[0]
    opt = pe+24; optsz = struct.unpack_from('<H', d, pe+20)[0]
    base = struct.unpack_from('<I', d, opt+28)[0]
    secs = []
    for i in range(struct.unpack_from('<H', d, pe+6)[0]):
        o = opt+optsz+i*40
        name = d[o:o+8].rstrip(b'\0').decode('latin1')
        vs,va,rs,rp = struct.unpack_from('<IIII', d, o+8)
        secs.append((name,va,vs,rp,rs))
    def r2o(rva):
        for n,va,vs,rp,rs in secs:
            if va <= rva < va+max(vs,rs): return rp+(rva-va)
        return None
    def cstr(rva):
        o = r2o(rva); return d[o:d.index(b'\0',o)].decode('latin1')
    dd = opt+96
    imp_rva, _ = struct.unpack_from('<II', d, dd+8)
    o = r2o(imp_rva); imports = []
    while True:
        oft,_,_,name_rva,ft = struct.unpack_from('<IIIII', d, o)
        if not oft and not name_rva: break
        dll = cstr(name_rva)
        thunk = r2o(oft or ft); i = 0
        while True:
            v = struct.unpack_from('<I', d, thunk+i*4)[0]
            if not v: break
            if v & 0x80000000:
                name = f'Ordinal{v & 0xffff}'
            else:
                name = cstr(v+2)  # skip hint
            imports.append({'dll':dll,'name':name,'iat_va':base+ft+i*4})
            i += 1
        o += 20
    # delay-load imports (steam_api.dll): same IAT-slot dispatch
    delay_rva = rd32_delay(d, dd)
    if delay_rva:
        o = r2o(delay_rva)
        while True:
            attrs,name_rva,hmod,iat,int_rva = struct.unpack_from('<IIIII', d, o)
            if not name_rva: break
            dll = cstr(name_rva); thunk = r2o(int_rva); i = 0
            while True:
                v = struct.unpack_from('<I', d, thunk+i*4)[0]
                if not v: break
                name = f'Ordinal{v & 0xffff}' if v & 0x80000000 else cstr(v+2)
                imports.append({'dll':dll,'name':name,'iat_va':base+iat+i*4})
                i += 1
            o += 32
    return base, imports

def rd32_delay(d, dd):
    return struct.unpack_from('<I', d, dd+13*8)[0]

def main():
    base, imports = parse_imports(EXE)
    counts = collections.Counter(i['dll'] for i in imports)
    os.makedirs(os.path.join(ROOT,'build'), exist_ok=True)
    json.dump({str(i['iat_va']):[i['dll'],i['name']] for i in imports},
              open(os.path.join(ROOT,'build','imports.json'),'w'), indent=0)
    k32_hdr = open(os.path.join(ROOT,'src','runtime','kernel32.h')).read()
    implemented = set(re.findall(r'void ac4_k32_(\w+)\(Cpu\*c\);', k32_hdr))
    boot_hdr = open(os.path.join(ROOT,'src','runtime','bootshims.h')).read()
    boot_impl = set(re.findall(r'void ac4_boot_(\w+)\(Cpu\*c\);', boot_hdr))
    # Round24: named GFSDK entry points (mangled substring -> shim),
    # was one indistinguishable GFSDK_Generic for all 17.
    gfsdk_named = [
        ('NV_SSAO_Initialize','GFSDK_SSAO_Initialize'),
        ('NV_SSAO_SetInputDepths','GFSDK_SSAO_SetInputDepths'),
        ('NV_SSAO_ReleaseResources','GFSDK_SSAO_ReleaseResources'),
        ('NV_SSAO_RenderAO','GFSDK_SSAO_RenderAO'),
        ('NV_SSAO_SetParameters','GFSDK_SSAO_SetParameters'),
        ('NV_SSAO_SetInputNormals','GFSDK_SSAO_SetInputNormals'),
        ('NV_ShadowLib_AddBuffer','GFSDK_Shadow_AddBuffer'),
        ('NV_ShadowLib_OpenDX','GFSDK_Shadow_OpenDX'),
        ('NV_ShadowLib_CloseDX','GFSDK_Shadow_CloseDX'),
        ('NV_ShadowLib_FinalizeBuffer','GFSDK_Shadow_FinalizeBuffer'),
        ('NV_ShadowLib_RenderBufferUsingExternalMap','GFSDK_Shadow_RenderExternal'),
        ('NV_ShadowLib_ClearBuffer','GFSDK_Shadow_ClearBuffer'),
        ('NV_ShadowLib_RemoveBuffer','GFSDK_Shadow_RemoveBuffer'),
        ('GFSDK_GodraysLib_RenderVolume','GFSDK_Godrays_RenderVolume'),
        ('GFSDK_GodraysLib_GetVersion','GFSDK_Godrays_GetVersion'),
        ('GFSDK_GodraysLib_OpenDX','GFSDK_Godrays_OpenDX'),
        ('GFSDK_GodraysLib_CloseDX','GFSDK_Godrays_CloseDX'),
    ]
    def boot_ident(dll, name):
        if name.startswith('?'):
            for sub, ident in gfsdk_named:
                if sub in name:
                    return ident
            return 'GFSDK_Generic'
        n = name.lstrip('_')
        n = re.sub(r'@\d+$', '', n)
        if name.startswith('Ordinal'):
            stem = re.sub(r'[^A-Za-z0-9]', '_', dll.split('.')[0])
            return f'{stem}_{name}'
        return n
    k32_names = {i['name'] for i in imports if i['dll'].upper()=='KERNEL32.DLL'}
    missing = implemented - k32_names
    if missing:
        print(f'WARNING: kernel32.h declares non-imported names: {sorted(missing)}')
    wired = 0
    hdr = ['/* Generated by src/lifter/gen_imports.py - do not edit. Private/local only. */',
           '#ifndef AC4_IMPORTS_H','#define AC4_IMPORTS_H','#include "cpu.h"',
           f'#define AC4_IMPORT_COUNT {len(imports)}',
           'typedef struct { uint32_t iat_va; const char*dll; const char*name; Ac4Fn fn; } Ac4Import;',
           'extern const Ac4Import ac4_imports[AC4_IMPORT_COUNT];',
           'const Ac4Import* ac4_import_by_iat(uint32_t iat_va);',
           'const Ac4Import* ac4_import_by_name(const char*dll,const char*name);',
           '#endif','']
    open(os.path.join(ROOT,'src','runtime','imports.h'),'w').write('\n'.join(hdr))
    lines = ['/* Generated by src/lifter/gen_imports.py - do not edit. Private/local only.',
             ' * Implemented imports dispatch to kernel32.c / bootshims.c;',
             ' * every other stub logs DLL!name and aborts: nothing silently fakes success. */',
             '#include "imports.h"','#include "kernel32.h"','#include "bootshims.h"',
             '#include <stdio.h>','#include <stdlib.h>','',
             'static int ci_eq_gen(const char*a,const char*b){',
             '  while(*a&&*b){ char x=*a++,y=*b++;',
             "    if(x>='A'&&x<='Z')x+=32; if(y>='A'&&y<='Z')y+=32; if(x!=y) return 0; }",
             '  return *a==*b; }',
             'static int eq_gen(const char*a,const char*b){',
             '  while(*a&&*b){ if(*a++!=*b++) return 0; } return *a==*b; }','']
    for idx,imp in enumerate(imports):
        if imp['dll'].upper()=='KERNEL32.DLL' and imp['name'] in implemented:
            wired += 1
            lines.append(f'static void imp_{idx}(Cpu*c){{ ac4_k32_{imp["name"]}(c); }}')
        elif boot_ident(imp['dll'], imp['name']) in boot_impl:
            wired += 1
            lines.append(f'static void imp_{idx}(Cpu*c){{ ac4_boot_{boot_ident(imp["dll"], imp["name"])}(c); }}')
        else:
            lines.append(f'static void imp_{idx}(Cpu*c){{ (void)c; '
                         f'fprintf(stderr,"AC4 import not implemented: %s!%s\\n","{imp["dll"]}","{imp["name"]}"); abort(); }}')
    lines.append('')
    lines.append('const Ac4Import ac4_imports[AC4_IMPORT_COUNT] = {')
    for idx,imp in enumerate(imports):
        lines.append(f'  {{0x{imp["iat_va"]:08x}u, "{imp["dll"]}", "{imp["name"]}", imp_{idx}}},')
    lines += ['};','',
              'const Ac4Import* ac4_import_by_iat(uint32_t iat_va){',
              '  /* table is IAT-sorted by construction per DLL block; linear scan is',
              '   * fine for stub dispatch, binary search with the full lift. */',
              '  for(int i=0;i<AC4_IMPORT_COUNT;i++)',
              '    if(ac4_imports[i].iat_va==iat_va) return &ac4_imports[i];',
              '  return NULL;','}','',
              'const Ac4Import* ac4_import_by_name(const char*dll,const char*name){',
              '  for(int i=0;i<AC4_IMPORT_COUNT;i++)',
              '    if((!dll||ci_eq_gen(ac4_imports[i].dll,dll))',
              '       && eq_gen(ac4_imports[i].name,name)) return &ac4_imports[i];',
              '  return NULL;','}','']
    open(os.path.join(ROOT,'src','runtime','imports.c'),'w').write('\n'.join(lines))
    print(f'imports: {len(imports)} across {len(counts)} DLLs, '
          f'{wired} wired to kernel32 shims, {len(imports)-wired} abort stubs')
    for dll,c in counts.most_common(): print(f'  {dll}: {c}')

if __name__ == '__main__':
    main()
