import pathlib
p = pathlib.Path.home()/"workspace/ac4-ios/src/lifter/lift.py"
src = p.read_text()

extra_sse = '''
        if m in ('movlpd','movhpd','movlps','movhps') and len(ops)==2:
            hi = 'h' in m[3:5]
            n = self.xmm_idx(ops[0])
            if n is not None and ops[1].type==X86_OP_MEM:
                a = self.addr_expr(ops[1])
                if a is None: return None
                lane = 1 if hi else 0
                return [f'c->xmm[{n}].q[{lane}] = mem_r64(c, {a});']
            n = self.xmm_idx(ops[1])
            if n is not None and ops[0].type==X86_OP_MEM:
                a = self.addr_expr(ops[0])
                if a is None: return None
                lane = 1 if hi else 0
                return [f'mem_w64(c, {a}, c->xmm[{n}].q[{lane}]);']
            return None
        if m in ('rsqrtps','rcpps','rsqrtss','rcpss') and len(ops)==2:
            n = self.xmm_idx(ops[0])
            if n is None: return None
            if m.endswith('ps'):
                s = self.xmm_src128(ops[1])
                if s is None: return None
                t = self.fresh()
                expr = (lambda i: f'(1.0f/__builtin_sqrtf({t}.f[{i}]))') if 'rsqrt' in m else (lambda i: f'(1.0f/{t}.f[{i}])')
                return [f'Ac4Xmm {t} = {s};'] + [f'c->xmm[{n}].f[{i}] = {expr(i)};' for i in range(4)]
            s = self.f32_src(ops[1])
            if s is None: return None
            expr = f'(1.0f/__builtin_sqrtf({s}))' if 'rsqrt' in m else f'(1.0f/({s}))'
            return [f'c->xmm[{n}].f[0] = {expr};']
        # cmpps family: cmpeqps/cmpltps/cmpleps/cmpunordps/cmpneqps/cmpnltps/cmpnleps/cmpordps (+ss)
        if m.startswith('cmp') and (m.endswith('ps') or m.endswith('ss')) and len(ops)==2:
            pred = m[3:-2]
            conds = {'eq':'==','lt':'<','le':'<=','neq':'!=','nlt':'>=','nle':'>'}
            n = self.xmm_idx(ops[0])
            if n is None: return None
            if m.endswith('ps'):
                s = self.xmm_src128(ops[1])
                if s is None: return None
                t = self.fresh(); lines = [f'Ac4Xmm {t} = {s};']
                for i in range(4):
                    if pred=='unord': cnd = f'(c->xmm[{n}].f[{i}]!=c->xmm[{n}].f[{i}] || {t}.f[{i}]!={t}.f[{i}])'
                    elif pred=='ord': cnd = f'(c->xmm[{n}].f[{i}]==c->xmm[{n}].f[{i}] && {t}.f[{i}]=={t}.f[{i}])'
                    elif pred in conds: cnd = f'(c->xmm[{n}].f[{i}] {conds[pred]} {t}.f[{i}])'
                    else: return None
                    lines.append(f'c->xmm[{n}].u[{i}] = {cnd} ? 0xffffffffu : 0u;')
                return lines
            s = self.f32_src(ops[1])
            if s is None: return None
            t = self.fresh()
            if pred=='unord': cnd = f'(c->xmm[{n}].f[0]!=c->xmm[{n}].f[0] || {t}!={t})'
            elif pred=='ord': cnd = f'(c->xmm[{n}].f[0]==c->xmm[{n}].f[0] && {t}=={t})'
            elif pred in conds: cnd = f'(c->xmm[{n}].f[0] {conds[pred]} {t})'
            else: return None
            return [f'float {t} = {s};', f'c->xmm[{n}].u[0] = {cnd} ? 0xffffffffu : 0u;']
        if m in ('pslld','psrld','psrad','psllq','psrlq','psllw','psrlw','psraw') and len(ops)==2:
            n = self.xmm_idx(ops[0])
            if n is None: return None
            if ops[1].type==X86_OP_IMM: cnt = str(ops[1].imm & 63)
            else:
                s = self.xmm_idx(ops[1])
                if s is None: return None
                cnt = f'(c->xmm[{s}].u[0] & 63)'
            lane = 'q' if m.endswith('q') else 'u'
            lanes = 2 if lane=='q' else 4
            t = self.fresh(); lines = [f'uint32_t {t} = {cnt};']
            for i in range(lanes):
                if 'psll' in m: expr = f'(c->xmm[{n}].{lane}[{i}] << {t})'
                elif 'psra' in m: expr = f'(uint{"64" if lane=="q" else "32"}_t)((int{"64" if lane=="q" else "32"}_t)c->xmm[{n}].{lane}[{i}] >> {t})'
                else: expr = f'(c->xmm[{n}].{lane}[{i}] >> {t})'
                lines.append(f'c->xmm[{n}].{lane}[{i}] = ({t} >= {64 if lane=="q" else 32}) ? '
                             f'{"(uint64_t)((int64_t)c->xmm["+str(n)+"].q["+str(i)+"]>>63)" if m=="psrad" else "0"} : {expr};')
            return lines
        return None
'''
# insert before final return None of lift_sse (the one right before def x87_mem_src)
anchor = "        return None\n\n    def x87_mem_src(self, op):"
assert anchor in src
src = src.replace(anchor, extra_sse + "\n    def x87_mem_src(self, op):", 1)

# fcompi/fucomi (no pop) in x87: extend fucomip branch
src = src.replace("if m in ('fucomip','fcomip') and len(ops)>=1:",
                  "if m in ('fucomip','fcomip','fucomi','fcomi') and len(ops)>=1:")
src = src.replace("""            return [f'c->eflags = ac4_flags_fucomip(c->eflags, ac4_st(c,0), ac4_st(c,{i}));',
                    'ac4_fpop(c);']""",
"""            lines = [f'c->eflags = ac4_flags_fucomip(c->eflags, ac4_st(c,0), ac4_st(c,{i}));']
            if m.endswith('ip'): lines.append('ac4_fpop(c);')
            return lines""")

# integer extras dispatch: adc/sbb/mul/div/idiv/imul1/lahf/shld/shrd/string ops
extra_int = '''
        if m in ('adc','sbb') and len(ops)==2:
            a = self.op_read(ops[0]); b = self.op_read(ops[1])
            if a is None or b is None: return None
            sz = ops[0].size
            if sz not in (1,2,4): return None
            ta, tb, tc, tr = self.fresh(), self.fresh(), self.fresh(), self.fresh()
            w = self.op_write(ops[0], tr)
            if w is None: return None
            if m=='adc':
                return [f'uint32_t {ta} = {a};', f'uint32_t {tb} = {b};',
                        f'uint32_t {tc} = (c->eflags & FL_CF) ? 1u : 0u;',
                        f'uint32_t {tr} = ({ta} + {tb} + {tc}) & ac4_mask({sz});',
                        f'c->eflags = ac4_flags_add(c->eflags, {ta}, {tb}+{tc}, {tr}, {sz});',
                        f'if({tc} && ({ta} & ac4_mask({sz})) + ({tb} & ac4_mask({sz})) >= ac4_mask({sz})) c->eflags |= FL_CF;',
                        w]
            return [f'uint32_t {ta} = {a};', f'uint32_t {tb} = {b};',
                    f'uint32_t {tc} = (c->eflags & FL_CF) ? 1u : 0u;',
                    f'uint32_t {tr} = ({ta} - {tb} - {tc}) & ac4_mask({sz});',
                    f'c->eflags = ac4_flags_sub(c->eflags, {ta}, {tb}+{tc}, {tr}, {sz});',
                    f'if({tc} && ({ta} & ac4_mask({sz})) <= ({tb} & ac4_mask({sz}))) c->eflags |= FL_CF;',
                    w]
        if m in ('mul','imul') and len(ops)==1:
            s = self.op_read(ops[0])
            if s is None: return None
            sz = ops[0].size; t = self.fresh()
            if sz==4:
                if m=='mul':
                    return [f'uint64_t {t} = (uint64_t)c->eax * (uint32_t)({s});',
                            f'c->eax = (uint32_t){t};', f'c->edx = (uint32_t)({t}>>32);']
                return [f'int64_t {t} = (int64_t)(int32_t)c->eax * (int32_t)({s});',
                        f'c->eax = (uint32_t){t};', f'c->edx = (uint32_t)((uint64_t){t}>>32);']
            if sz==2:
                if m=='mul':
                    return [f'uint32_t {t} = ac4_get_lo16(c->eax) * ac4_get_lo16({s});',
                            f'c->eax = ac4_set_lo16(c->eax, {t});',
                            f'c->edx = ac4_set_lo16(c->edx, {t}>>16);']
                return [f'int32_t {t} = (int32_t)(int16_t)ac4_get_lo16(c->eax) * (int16_t)ac4_get_lo16({s});',
                        f'c->eax = ac4_set_lo16(c->eax, (uint32_t){t});',
                        f'c->edx = ac4_set_lo16(c->edx, (uint32_t){t}>>16);']
            if sz==1:
                if m=='mul':
                    return [f'uint32_t {t} = ac4_get_lo8(c->eax) * ac4_get_lo8({s});',
                            f'c->eax = ac4_set_lo16(c->eax, {t});']
                return [f'int32_t {t} = (int32_t)(int8_t)ac4_get_lo8(c->eax) * (int8_t)ac4_get_lo8({s});',
                        f'c->eax = ac4_set_lo16(c->eax, (uint32_t){t});']
            return None
        if m in ('div','idiv') and len(ops)==1:
            s = self.op_read(ops[0])
            if s is None: return None
            sz = ops[0].size; t = self.fresh()
            guard = f'if(!{t}) ac4_todo(c, 0x{va:08x}u, "{m} by zero");'
            if sz==4:
                if m=='div':
                    return [f'uint32_t {t} = {s};', guard,
                            f'{{ uint64_t dvd = ((uint64_t)c->edx<<32) | c->eax;',
                            f'  c->eax = (uint32_t)(dvd / {t}); c->edx = (uint32_t)(dvd % {t}); }}']
                return [f'int32_t {t} = (int32_t)({s});', guard,
                        f'{{ int64_t dvd = (int64_t)(((uint64_t)c->edx<<32) | c->eax);',
                        f'  c->eax = (uint32_t)(dvd / {t}); c->edx = (uint32_t)(dvd % {t}); }}']
            if sz==2:
                if m=='div':
                    return [f'uint32_t {t} = ac4_get_lo16({s});', guard,
                            f'{{ uint32_t dvd = (ac4_get_lo16(c->edx)<<16) | ac4_get_lo16(c->eax);',
                            f'  c->eax = ac4_set_lo16(c->eax, dvd / {t});',
                            f'  c->edx = ac4_set_lo16(c->edx, dvd % {t}); }}']
                return [f'int32_t {t} = (int16_t)ac4_get_lo16({s});', guard,
                        f'{{ int32_t dvd = (int32_t)((ac4_get_lo16(c->edx)<<16) | ac4_get_lo16(c->eax));',
                        f'  c->eax = ac4_set_lo16(c->eax, (uint32_t)(dvd / {t}));',
                        f'  c->edx = ac4_set_lo16(c->edx, (uint32_t)(dvd % {t})); }}']
            if sz==1:
                if m=='div':
                    return [f'uint32_t {t} = ac4_get_lo8({s});', guard,
                            f'{{ uint32_t dvd = ac4_get_lo16(c->eax);',
                            f'  c->eax = ac4_set_lo8(c->eax, dvd / {t});',
                            f'  c->eax = ac4_set_hi8(c->eax, dvd % {t}); }}']
                return [f'int32_t {t} = (int8_t)ac4_get_lo8({s});', guard,
                        f'{{ int32_t dvd = (int16_t)ac4_get_lo16(c->eax);',
                        f'  c->eax = ac4_set_lo8(c->eax, (uint32_t)(dvd / {t}));',
                        f'  c->eax = ac4_set_hi8(c->eax, (uint32_t)(dvd % {t})); }}']
            return None
        if m == 'lahf':
            return ['c->eax = ac4_set_hi8(c->eax, (c->eflags & (FL_SF|FL_ZF|FL_AF|FL_PF|FL_CF)) | 0x02u);']
        if m in ('shld','shrd') and len(ops)==3:
            a = self.op_read(ops[0]); b = self.op_read(ops[1])
            if a is None or b is None: return None
            if ops[2].type==X86_OP_IMM: cnt = f'({ops[2].imm & 31}u)'
            elif ops[2].type==X86_OP_REG and ops[2].reg==X86_REG_CL: cnt = '(ac4_get_lo8(c->ecx) & 31u)'
            else: return None
            ta, tb, tc, tr = self.fresh(), self.fresh(), self.fresh(), self.fresh()
            w = self.op_write(ops[0], tr)
            if w is None: return None
            if m=='shld':
                expr = f'({ta} << {tc}) | ({tb} >> ((32 - {tc}) & 31))'
            else:
                expr = f'({ta} >> {tc}) | ({tb} << ((32 - {tc}) & 31))'
            return [f'uint32_t {ta} = {a};', f'uint32_t {tb} = {b};', f'uint32_t {tc} = {cnt};',
                    f'uint32_t {tr} = {tc} ? ({expr}) : {ta};',
                    f'if({tc}) c->eflags = ac4_flags_logic(c->eflags, {tr}, 4);', w]
        if m in ('rep movsd','rep movsb','rep movsw','rep stosd','rep stosb','rep stosw',
                 'movsd','movsb','movsw','stosd','stosb','stosw','lodsd','lodsb','lodsw'):
            # note: plain movsd here is the string op only when no operands
            if ops: return None
            rep = m.startswith('rep ')
            base_m = m[4:] if rep else m
            sz = {'b':1,'w':2,'d':4}[base_m[-1]]
            step = f'((c->eflags & FL_DF) ? -{sz} : {sz})'
            if base_m.startswith('movs'):
                body = [f'mem_w{sz*8}(c, c->edi, mem_r{sz*8}(c, c->esi));',
                        f'c->esi += {step};', f'c->edi += {step};']
            elif base_m.startswith('stos'):
                src = {1:'ac4_get_lo8(c->eax)',2:'ac4_get_lo16(c->eax)',4:'c->eax'}[sz]
                body = [f'mem_w{sz*8}(c, c->edi, {src});', f'c->edi += {step};']
            else:
                if sz==1: body = ['c->eax = ac4_set_lo8(c->eax, mem_r8(c, c->esi));', f'c->esi += {step};']
                elif sz==2: body = ['c->eax = ac4_set_lo16(c->eax, mem_r16(c, c->esi));', f'c->esi += {step};']
                else: body = ['c->eax = mem_r32(c, c->esi);', f'c->esi += {step};']
            if rep:
                return ['while(c->ecx){'] + ['  '+l for l in body] + ['  c->ecx--;', '}']
            return body
        if m in ('cld','std'):
            return ['c->eflags &= ~FL_DF;'] if m=='cld' else ['c->eflags |= FL_DF;']
'''
anchor2 = "        if m == 'cdq':"
assert anchor2 in src
src = src.replace(anchor2, extra_int + anchor2, 1)
# dispatch prefixes for new SSE mnemonics
src = src.replace("'unpck','movhlps'", "'unpck','movhlps','movlpd','movhpd','movlps','movhps','rsqrt','rcp','cmp','psll','psrl','psra'")
p.write_text(src)
print('patched2b', len(src))
