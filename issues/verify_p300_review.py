"""Local audit evidence only. Does not build the port, run the game, or use a network."""
import argparse
import ast
import contextlib
import hashlib
import io
import json
import os
import re
import shutil
import stat
import subprocess
import sys
import tempfile
import types
import warnings
from collections import Counter
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
GEN = ROOT / 'private/app/generated/default'
SCOPE = HERE / '2026-11-28-audit-scope.txt'


def scan():
    """Check every inventoried regular source file. Never traverse a link in an input path."""
    names = SCOPE.read_text(encoding='utf-8').splitlines()
    if not names or len(names) != len(set(names)):
        raise ValueError('Empty or duplicate entries in source manifest')
    checked_dirs, errors, syntax_errors, conflicts = set(), [], [], []
    digest = hashlib.sha256()
    files = lines = size = parsed = chunks = 0
    defined, adjustors, reg = Counter(), set(), []
    define = re.compile(rb'^DEFINE_REX_FUNC\((\w+)\)\s*\{', re.M)
    register = re.compile(rb'^\s*registrar->SetFunction\(\s*(0x[0-9A-Fa-f]+)\s*,\s*(\w+)\s*\)', re.M)
    for name in names:
        rel = Path(name)
        if rel.is_absolute() or rel.anchor or '..' in rel.parts:
            raise ValueError(name)
        p = ROOT / rel
        try:
            for node in [*reversed(p.parents), p]:
                if node == ROOT or ROOT not in node.parents or node in checked_dirs:
                    continue
                st = node.lstat()
                if stat.S_ISLNK(st.st_mode) or getattr(st, 'st_file_attributes', 0) & 1024:
                    raise ValueError('linked/reparse entry')
                if node != p:
                    if not stat.S_ISDIR(st.st_mode):
                        raise ValueError('not a directory')
                    checked_dirs.add(node)
                elif not stat.S_ISREG(st.st_mode):
                    raise ValueError('not a regular file')
            data = p.read_bytes()
            if len(data) != st.st_size or p.stat().st_mtime_ns != st.st_mtime_ns:
                raise ValueError('changed during read')
        except (OSError, ValueError) as exc:
            errors.append([name, str(exc)])
            continue
        files += 1
        lines += data.count(b'\n') + int(bool(data) and not data.endswith(b'\n'))
        size += len(data)
        digest.update(name.encode('utf-8') + b'\0' + hashlib.sha256(data).digest())
        if (data.startswith(b'<<<<<<< ') or b'\n<<<<<<< ' in data) and b'\n>>>>>>> ' in data:
            conflicts.append(name)
        if p.suffix.lower() == '.py':
            parsed += 1
            try:
                with warnings.catch_warnings():
                    warnings.simplefilter('ignore')
                    compile(data, name, 'exec', dont_inherit=True)
            except (SyntaxError, ValueError) as exc:
                syntax_errors.append([name, str(exc)])
        if p.parent == GEN and re.fullmatch(r'timeshift_recomp\.\d+\.cpp', p.name):
            chunks += 1
            defined.update(define.findall(data))
        if p == GEN / 'timeshift_thunk_adjustors.cpp':
            adjustors.update(define.findall(data))
        if p == GEN / 'timeshift_register.cpp':
            reg = register.findall(data)
    addresses = Counter(int(address, 16) for address, _ in reg)
    numeric = {n for _, n in reg if re.fullmatch(rb'sub_[0-9A-Fa-f]{8}', n)}
    report = dict(files=files, bytes=size, lines=lines, manifest=len(names), errors=errors,
                  tree_hash=digest.hexdigest(), python=sys.version.split()[0], python_files=parsed,
                  syntax_errors=syntax_errors, conflict_marker_pairs=conflicts, guest_chunks=chunks,
                  guest_definitions=sum(defined.values()), duplicate_definition_names=sum(v>1 for v in defined.values()),
                  registration_rows=len(reg), duplicate_registration_addresses=sum(v>1 for v in addresses.values()),
                  numeric_targets=len(numeric), numeric_targets_not_defined_in_chunks=len(numeric-defined.keys()),
                  separate_adjustors=len(adjustors), numeric_unresolved_after_adjustors=len(numeric-defined.keys()-adjustors),
                  mismatched_numeric_address=sum(int(n[4:],16)!=int(a,16) for a,n in reg if n in numeric))
    print(json.dumps(report, sort_keys=True))
    return int(bool(errors or syntax_errors or conflicts or not chunks or not reg))


def gate():
    """Test actual acceptance logic. No disk writes, compiler, SDK, game files or hardware."""
    from unittest.mock import MagicMock
    script = ROOT / 'tools/build_switch_app.py'
    tree = ast.parse(script.read_bytes(), str(script))
    audit = next(n for n in tree.body if isinstance(n, ast.FunctionDef) and n.name == 'audit_candidate')
    hookset = next(ast.literal_eval(n.value) for n in ast.walk(audit) if isinstance(n, ast.Assign)
                   and any(isinstance(t, ast.Name) and t.id == 'expected_ts_hooks' for t in n.targets))
    cases = [('strong', 'T', sorted(hookset), 0, True), ('weak', 'W', sorted(hookset), 0, False),
             ('missing', 'T', sorted(hookset)[1:], 0, False), ('empty optimized', 'T', [], 1, False)]
    wrong = 0
    for label, kind, names, opt, expected in cases:
        out = ''.join('0000000080000000 '+kind+' '+n+'\n' for n in names)
        elf, nro, analysis = MagicMock(), MagicMock(), MagicMock()
        elf.__str__.return_value, nro.__str__.return_value = 'dummy.elf', 'dummy.nro'
        elf.stat.return_value.st_size = nro.stat.return_value.st_size = 23
        def fake_nm(cmd, **kwargs):
            if cmd != ['audit-nm','--defined-only','dummy.elf']:
                raise ValueError('Unexpected command')
            return types.SimpleNamespace(stdout=out, returncode=0)
        env = dict(Path=Path, sha256_file=lambda _: '00'*32, re=re, json=json, time=__import__('time'),
                   ANALYSIS=analysis, AARCH64_NM='audit-nm', subprocess=types.SimpleNamespace(run=fake_nm))
        exec(compile(ast.Module([audit], []), str(script), 'exec', optimize=opt), env)
        try:
            with contextlib.redirect_stdout(io.StringIO()):
                env['audit_candidate'](elf, nro)
            rec = json.loads(analysis.__truediv__.return_value.write_text.call_args.args[0])
            ok = rec['status'] == 'PASS'
            print(label, rec['status'], 'hooks=', rec['timeshift_hooks_count'], 'objects=', rec['objects_linked'])
        except AssertionError:
            ok = False
            print(label, 'REJECT')
        wrong += ok != expected
    print('incorrect decisions:', wrong)
    return int(bool(wrong))


def extract(path, signature):
    text = path.read_text(encoding='utf-8')
    start = text.index('\n'+signature+' {') + 1
    if text.count('\n'+signature+' {') != 1:
        raise ValueError('ambiguous definition: '+signature)
    return text[start:text.index('\n}', start)+2]+'\n'


PRELUDE = r'''#include <array>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
static_assert(std::endian::native == std::endian::little);
union R { uint64_t u64; int64_t s64; uint32_t u32; };
struct CR { bool eq; template<class T> void compare(T x,T y,unsigned) {eq=x==y;} };
struct PPCContext {R r1,r3,r10,r11,r12,r30,r31; uint64_t lr; unsigned xer; CR cr6;};
using Bank=std::array<uint8_t,8192>;
static void bound(uint32_t a,unsigned n){if(a>8192u-n)std::abort();}
static uint64_t get(const uint8_t*b,uint32_t a,unsigned n){bound(a,n);uint64_t v=0;for(unsigned i=0;i<n;i++)v=(v<<8)|b[a+i];return v;}
static void put(uint8_t*b,uint32_t a,unsigned n,uint64_t v){bound(a,n);for(unsigned i=n;i;i--){b[a+i-1]=uint8_t(v);v>>=8;}}
static const uint8_t* GuestReadPtr(const uint8_t*b,uint32_t a){bound(a,4);return b+a;}
static uint32_t LoadBeU32(const uint8_t*p){return (uint32_t(p[0])<<24)|(uint32_t(p[1])<<16)|(uint32_t(p[2])<<8)|p[3];}
#define REX_LOAD_U8(a) get(base,uint32_t(a),1)
#define REX_LOAD_U32(a) get(base,uint32_t(a),4)
#define REX_LOAD_U64(a) get(base,uint32_t(a),8)
#define REX_STORE_U32(a,v) put(base,uint32_t(a),4,v)
#define REX_STORE_U64(a,v) put(base,uint32_t(a),8,v)
#define REX_FUNC_PROLOGUE() ((void)0)
#define DEFINE_REX_FUNC(n) static void n(PPCContext&ctx,uint8_t*base)
#define REX_EXTERN(n) static void native_predicate(PPCContext&ctx,uint8_t*base)
'''
DRIVER = r'''int main(){ unsigned cases=0, mismatch=0; const unsigned obj=256,sub=1536,ptr=2048,peer=2560,s1=3328,s2=3584;
for(unsigned enabled:{0u,1u})for(unsigned flag:{0u,1u})for(unsigned handle:{0u,1u,2u})for(unsigned a:{0u,1u})for(unsigned b:{0u,1u}){
 Bank orig{}; put(orig.data(),obj+476,4,sub); orig[sub+24]=enabled; orig[sub+28]=flag;
 put(orig.data(),sub+32,4,handle?ptr:0);put(orig.data(),ptr,4,handle==2?peer:0);
 put(orig.data(),obj+552,4,s1);put(orig.data(),peer+552,4,s2);put(orig.data(),s1+4,4,a);put(orig.data(),s2+4,4,b);
 Bank fast=orig; PPCContext g{};g.r1.u64=7936;g.r3.u64=obj;PPCContext h=g;
 sub_822EA278(g,orig.data());native_predicate(h,fast.data());++cases;
 if(g.r3.u32!=h.r3.u32){++mismatch;std::printf("enabled=%u flag=%u handle=%u selfBit=%u peerBit=%u guest=%u native=%u\n",enabled,flag,handle,a,b,g.r3.u32,h.r3.u32);}
}std::printf("cases=%u mismatches=%u\n",cases,mismatch);return mismatch?1:0;}
'''


def predicate():
    """Compare live source bodies on host, limited to one return value, not game behavior/ABI timing."""
    bodies = [extract(GEN / ('timeshift_recomp.'+str(chunk)+'.cpp'), 'DEFINE_REX_FUNC('+symbol+')')
              for chunk,symbol in [(34,'sub_822EC1D0'),(68,'sub_822EC340'),(54,'sub_822EA278')]]
    bodies += [extract(ROOT/'adapter/presentation_hooks.cpp','REX_EXTERN(sub_822EA278)')]
    clang = shutil.which('clang++')
    if not clang:
        raise RuntimeError('Run predicate in WSL/Linux with clang++')
    with tempfile.TemporaryDirectory(prefix='ts-audit-guest-') as temp:
        exe = Path(temp)/'predicate'
        subprocess.run([clang,'-x','c++','-std=c++20','-O0','-','-o',str(exe)],
                       input=PRELUDE+'\n'.join(bodies)+DRIVER, text=True, check=True, cwd=temp)
        return subprocess.run([str(exe)], cwd=temp).returncode


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('check', choices=('scan','gate','predicate'))
    args = parser.parse_args()
    sys.exit({'scan':scan,'gate':gate,'predicate':predicate}[args.check]())
