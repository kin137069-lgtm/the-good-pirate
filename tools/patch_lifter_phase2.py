import pathlib
p = pathlib.Path.home()/"workspace/ac4-ios/src/lifter/lift.py"
src = p.read_text()

helpers = '''
    # ---- phase 2: SSE / x87 / atomics ----
    def xmm_idx(self, op):
        if op.type==X86_OP_REG and X86_REG_XMM0 <= op.reg <= X86_REG_XMM7:
            return op.reg - X86_REG_XMM0
        return None
    def xmm_src128(self, op):
        n = self.xmm_idx(op)
        if n is not None: return f'c->xmm[{n}]'
        if op.type==X86_OP_MEM and op.size==16:
            a = self.addr_expr(op)
            return f'mem_r128(c, {a})' if a else None
        return None
    def f32_src(self, op):
        n = self.xmm_idx(op)
        if n is not None: return f'c->xmm[{n}].f[0]'
        if op.type==X86_OP_MEM and op.size==4:
            a = self.addr_expr(op)
            return f'mem_rf32(c, {a})' if a else None
        return None
    def f64_src(self, op):
        n = self.xmm_idx(op)
        if n is not None: return f'c->xmm[{n}].d[0]'
        if op.type==X86_OP_MEM and op.size==8:
            a = self.addr_expr(op)
            return f'mem_rf64(c, {a})' if a else None
        return None
    def st_idx(self, op):
        if op.type==X86_OP_REG and X86_REG_ST0 <= op.reg <= X86_REG_ST7:
            return op.reg - X86_REG_ST0
        return None

    def lift_sse(self, ins):
        m, ops = ins.mnemonic, ins.operands
        # moves 128-bit (alignment faults of movaps/movdqa not modeled)
        if m in ('movaps','movups','movdqa','movdqu','movapd','movupd') and len(ops)==2:
            n = self.xmm_idx(ops[0])
            if n is not None:
                s = self.xmm_src128(ops[1])
                return [f'c->xmm[{n}] = {s};'] if s else None
            n = self.xmm_idx(ops[1])
            if n is not None and ops[0].type==X86_OP_MEM:
                a = self.addr_expr(ops[0])
                return [f'mem_w128(c, {a}, c->xmm[{n}]);'] if a else None
            return None
        if m in ('movss','movsd') and len(ops)==2:
            lane = 'f[0]' if m=='movss' else 'd[0]'
            srcf = self.f32_src if m=='movss' else self.f64_src
            n = self.xmm_idx(ops[0])
            if n is not None:
                s = srcf(ops[1])
                return [f'c->xmm[{n}].{lane} = {s};'] if s else None
            n = self.xmm_idx(ops[1])
            if n is not None and ops[0].type==X86_OP_MEM:
                a = self.addr_expr(ops[0])
                w = 'mem_wf32' if m=='movss' else 'mem_wf64'
                return [f'{w}(c, {a}, c->xmm[{n}].{lane});'] if a else None
            return None
        if m == 'movq' and len(ops)==2:
            n = self.xmm_idx(ops[0])
            if n is not None:
                s = self.xmm_idx(ops[1])
                if s is not None:
                    return [f'c->xmm[{n}].q[0] = c->xmm[{s}].q[0];', f'c->xmm[{n}].q[1] = 0;']
                if ops[1].type==X86_OP_MEM and ops[1].size==8:
                    a = self.addr_expr(ops[1])
                    return [f'c->xmm[{n}].q[0] = mem_r64(c, {a});', f'c->xmm[{n}].q[1] = 0;'] if a else None
                return None
            n = self.xmm_idx(ops[1])
            if n is not None and ops[0].type==X86_OP_MEM and ops[0].size==8:
                a = self.addr_expr(ops[0])
                return [f'mem_w64(c, {a}, c->xmm[{n}].q[0]);'] if a else None
            return None
        if m == 'movd' and len(ops)==2:
            n = self.xmm_idx(ops[0])
            if n is not None:
                s = self.op_read(ops[1])
                if s is None: return None
                return [f'c->xmm[{n}].u[0] = {s};', f'c->xmm[{n}].u[1] = 0;',
                        f'c->xmm[{n}].u[2] = 0;', f'c->xmm[{n}].u[3] = 0;']
            n = self.xmm_idx(ops[1])
            if n is not None:
                w = self.op_write(ops[0], f'c->xmm[{n}].u[0]')
                return [w] if w else None
            return None
        # packed/scalar float arithmetic
        arith = {'add':'+','sub':'-','mul':'*','div':'/'}
        for suf, lane, cnt, typ in (('ps','f',4,'float'),('pd','d',2,'double')):
            for name,oper in arith.items():
                if m == name+suf and len(ops)==2:
                    n = self.xmm_idx(ops[0]); s = self.xmm_src128(ops[1])
                    if n is None or s is None: return None
                    t = self.fresh()
                    lines = [f'Ac4Xmm {t} = {s};']
                    lines += [f'c->xmm[{n}].{lane}[{i}] = c->xmm[{n}].{lane}[{i}] {oper} {t}.{lane}[{i}];'
                              for i in range(cnt)]
                    return lines
            if m in ('min'+suf,'max'+suf) and len(ops)==2:
                n = self.xmm_idx(ops[0]); s = self.xmm_src128(ops[1])
                if n is None or s is None: return None
                t = self.fresh(); cmpop = '<' if m.startswith('min') else '>'
                lines = [f'Ac4Xmm {t} = {s};']
                lines += [f'c->xmm[{n}].{lane}[{i}] = (c->xmm[{n}].{lane}[{i}] {cmpop} {t}.{lane}[{i}]) '
                          f'? c->xmm[{n}].{lane}[{i}] : {t}.{lane}[{i}];' for i in range(cnt)]
                return lines
            if m == 'sqrt'+suf and len(ops)==2:
                n = self.xmm_idx(ops[0]); s = self.xmm_src128(ops[1])
                if n is None or s is None: return None
                t = self.fresh(); fn = '__builtin_sqrtf' if suf=='ps' else '__builtin_sqrt'
                lines = [f'Ac4Xmm {t} = {s};']
                lines += [f'c->xmm[{n}].{lane}[{i}] = {fn}({t}.{lane}[{i}]);' for i in range(cnt)]
                return lines
        for suf, lane, srcf in (('ss','f[0]',self.f32_src),('sd','d[0]',self.f64_src)):
            for name,oper in arith.items():
                if m == name+suf and len(ops)==2:
                    n = self.xmm_idx(ops[0]); s = srcf(ops[1])
                    if n is None or s is None: return None
                    return [f'c->xmm[{n}].{lane} = c->xmm[{n}].{lane} {oper} ({s});']
            if m in ('min'+suf,'max'+suf) and len(ops)==2:
                n = self.xmm_idx(ops[0]); s = srcf(ops[1])
                if n is None or s is None: return None
                t = self.fresh(); cmpop = '<' if m.startswith('min') else '>'
                return [f'{ "float" if suf=="ss" else "double"} {t} = {s};',
                        f'c->xmm[{n}].{lane} = (c->xmm[{n}].{lane} {cmpop} {t}) ? c->xmm[{n}].{lane} : {t};']
            if m == 'sqrt'+suf and len(ops)==2:
                n = self.xmm_idx(ops[0]); s = srcf(ops[1])
                if n is None or s is None: return None
                fn = '__builtin_sqrtf' if suf=='ss' else '__builtin_sqrt'
                return [f'c->xmm[{n}].{lane} = {fn}({s});']
        # packed logic
        logic = {'xorps':'^','xorpd':'^','pxor':'^','andps':'&','andpd':'&','pand':'&',
                 'orps':'|','orpd':'|','por':'|'}
        if m in logic and len(ops)==2:
            n = self.xmm_idx(ops[0]); s = self.xmm_src128(ops[1])
            if n is None or s is None: return None
            t = self.fresh()
            return [f'Ac4Xmm {t} = {s};'] + \
                   [f'c->xmm[{n}].u[{i}] {logic[m]}= {t}.u[{i}];' for i in range(4)]
        if m in ('andnps','andnpd','pandn') and len(ops)==2:
            n = self.xmm_idx(ops[0]); s = self.xmm_src128(ops[1])
            if n is None or s is None: return None
            t = self.fresh()
            return [f'Ac4Xmm {t} = {s};'] + \
                   [f'c->xmm[{n}].u[{i}] = ~c->xmm[{n}].u[{i}] & {t}.u[{i}];' for i in range(4)]
        # packed integer add/sub
        for name,oper,lane,cnt in (('paddd','+','u',4),('psubd','-','u',4),
                                   ('paddq','+','q',2),('psubq','-','q',2)):
            if m==name and len(ops)==2:
                n = self.xmm_idx(ops[0]); s = self.xmm_src128(ops[1])
                if n is None or s is None: return None
                t = self.fresh()
                return [f'Ac4Xmm {t} = {s};'] + \
                       [f'c->xmm[{n}].{lane}[{i}] {oper}= {t}.{lane}[{i}];' for i in range(cnt)]
        if m in ('paddb','psubb','paddw','psubw') and len(ops)==2:
            n = self.xmm_idx(ops[0]); s = self.xmm_src128(ops[1])
            if n is None or s is None: return None
            t = self.fresh(); oper = '+' if 'add' in m else '-'
            cnt = 16 if m.endswith('b') else 8
            cast = 'uint8_t' if m.endswith('b') else 'uint16_t'
            lines = [f'Ac4Xmm {t} = {s};']
            for i in range(cnt):
                off = i if cnt==16 else i*2
                lines.append(f'{{ {cast} v; memcpy(&v,&c->xmm[{n}].b[{off}],sizeof v); '
                             f'{cast} w; memcpy(&w,&{t}.b[{off}],sizeof w); '
                             f'v = ({cast})(v {oper} w); memcpy(&c->xmm[{n}].b[{off}],&v,sizeof v); }}')
            return lines
        # shuffles
        if m == 'shufps' and len(ops)==3 and ops[2].type==X86_OP_IMM:
            n = self.xmm_idx(ops[0]); s = self.xmm_src128(ops[1])
            if n is None or s is None: return None
            imm = ops[2].imm; ta, tb = self.fresh(), self.fresh()
            sel = [f'{ta}.f[{imm&3}]', f'{ta}.f[{(imm>>2)&3}]',
                   f'{tb}.f[{(imm>>4)&3}]', f'{tb}.f[{(imm>>6)&3}]']
            return [f'Ac4Xmm {ta} = c->xmm[{n}];', f'Ac4Xmm {tb} = {s};'] + \
                   [f'c->xmm[{n}].f[{i}] = {sel[i]};' for i in range(4)]
        if m == 'pshufd' and len(ops)==3 and ops[2].type==X86_OP_IMM:
            n = self.xmm_idx(ops[0]); s = self.xmm_src128(ops[1])
            if n is None or s is None: return None
            imm = ops[2].imm; t = self.fresh()
            return [f'Ac4Xmm {t} = {s};'] + \
                   [f'c->xmm[{n}].u[{i}] = {t}.u[{(imm>>(2*i))&3}];' for i in range(4)]
        if m in ('unpcklps','unpckhps','unpcklpd','unpckhpd') and len(ops)==2:
            n = self.xmm_idx(ops[0]); s = self.xmm_src128(ops[1])
            if n is None or s is None: return None
            ta, tb = self.fresh(), self.fresh()
            if m.endswith('ps'):
                base = 0 if 'unpckl' in m else 2
                sel = [f'{ta}.f[{base}]', f'{tb}.f[{base}]', f'{ta}.f[{base+1}]', f'{tb}.f[{base+1}]']
                return [f'Ac4Xmm {ta} = c->xmm[{n}];', f'Ac4Xmm {tb} = {s};'] + \
                       [f'c->xmm[{n}].f[{i}] = {sel[i]};' for i in range(4)]
            base = 0 if 'unpckl' in m else 1
            return [f'Ac4Xmm {ta} = c->xmm[{n}];', f'Ac4Xmm {tb} = {s};',
                    f'c->xmm[{n}].d[0] = {ta}.d[{base}];', f'c->xmm[{n}].d[1] = {tb}.d[{base}];']
        if m == 'movhlps' and len(ops)==2:
            n = self.xmm_idx(ops[0]); s = self.xmm_idx(ops[1])
            if n is None or s is None: return None
            return [f'c->xmm[{n}].f[0] = c->xmm[{s}].f[2];', f'c->xmm[{n}].f[1] = c->xmm[{s}].f[3];']
        if m == 'movlhps' and len(ops)==2:
            n = self.xmm_idx(ops[0]); s = self.xmm_idx(ops[1])
            if n is None or s is None: return None
            return [f'c->xmm[{n}].f[2] = c->xmm[{s}].f[0];', f'c->xmm[{n}].f[3] = c->xmm[{s}].f[1];']
        if m == 'movmskps' and len(ops)==2:
            s = self.xmm_idx(ops[1])
            if s is None: return None
            expr = ' | '.join(f'((c->xmm[{s}].u[{i}]>>31)<<{i})' for i in range(4))
            w = self.op_write(ops[0], f'({expr})')
            return [w] if w else None
        # compares
        if m in ('comiss','ucomiss') and len(ops)==2:
            n = self.xmm_idx(ops[0]); s = self.f32_src(ops[1])
            if n is None or s is None: return None
            return [f'c->eflags = ac4_flags_comiss(c->eflags, c->xmm[{n}].f[0], {s});']
        if m in ('comisd','ucomisd') and len(ops)==2:
            n = self.xmm_idx(ops[0]); s = self.f64_src(ops[1])
            if n is None or s is None: return None
            return [f'c->eflags = ac4_flags_comisd(c->eflags, c->xmm[{n}].d[0], {s});']
        # conversions
        if m in ('cvtsi2ss','cvtsi2sd') and len(ops)==2:
            n = self.xmm_idx(ops[0]); s = self.op_read(ops[1])
            if n is None or s is None: return None
            lane = 'f[0]' if m=='cvtsi2ss' else 'd[0]'
            cast = 'float' if m=='cvtsi2ss' else 'double'
            return [f'c->xmm[{n}].{lane} = ({cast})(int32_t)({s});']
        if m in ('cvttss2si','cvttsd2si','cvtss2si','cvtsd2si') and len(ops)==2:
            srcf = self.f32_src if 'ss' in m else self.f64_src
            s = srcf(ops[1])
            if s is None: return None
            helper = 'ac4_cvttss2si' if 'ss' in m else 'ac4_cvttsd2si'
            rnd = '__builtin_rintf' if m=='cvtss2si' else '__builtin_rint'
            expr = f'{helper}({s})' if m.startswith('cvtt') else f'{helper}({rnd}({s}))'
            w = self.op_write(ops[0], f'(uint32_t){expr}')
            return [w] if w else None
        if m == 'cvtss2sd' and len(ops)==2:
            n = self.xmm_idx(ops[0]); s = self.f32_src(ops[1])
            if n is None or s is None: return None
            return [f'c->xmm[{n}].d[0] = (double)({s});']
        if m == 'cvtsd2ss' and len(ops)==2:
            n = self.xmm_idx(ops[0]); s = self.f64_src(ops[1])
            if n is None or s is None: return None
            return [f'c->xmm[{n}].f[0] = (float)({s});']
        if m in ('cvtps2pd','cvttpd2dq','cvtpd2ps','cvttps2dq','cvtdq2ps') and len(ops)==2:
            n = self.xmm_idx(ops[0]); s = self.xmm_src128(ops[1])
            if n is None or s is None: return None
            t = self.fresh(); lines = [f'Ac4Xmm {t} = {s};']
            if m=='cvtps2pd':
                lines += [f'c->xmm[{n}].d[0] = (double){t}.f[0];', f'c->xmm[{n}].d[1] = (double){t}.f[1];']
            elif m=='cvtpd2ps':
                lines += [f'c->xmm[{n}].f[0] = (float){t}.d[0];', f'c->xmm[{n}].f[1] = (float){t}.d[1];',
                          f'c->xmm[{n}].f[2] = 0;', f'c->xmm[{n}].f[3] = 0;']
            elif m=='cvttps2dq':
                lines += [f'c->xmm[{n}].i[{i}] = ac4_cvttss2si({t}.f[{i}]);' for i in range(4)]
            elif m=='cvttpd2dq':
                lines += [f'c->xmm[{n}].i[0] = ac4_cvttsd2si({t}.d[0]);',
                          f'c->xmm[{n}].i[1] = ac4_cvttsd2si({t}.d[1]);',
                          f'c->xmm[{n}].i[2] = 0;', f'c->xmm[{n}].i[3] = 0;']
            else:
                lines += [f'c->xmm[{n}].f[{i}] = (float){t}.i[{i}];' for i in range(4)]
            return lines
        if m == 'ldmxcsr' and len(ops)==1 and ops[0].type==X86_OP_MEM:
            a = self.addr_expr(ops[0])
            return [f'c->mxcsr = mem_r32(c, {a});'] if a else None
        if m == 'stmxcsr' and len(ops)==1 and ops[0].type==X86_OP_MEM:
            a = self.addr_expr(ops[0])
            return [f'mem_w32(c, {a}, c->mxcsr);'] if a else None
        return None

    def x87_mem_src(self, op):
        if op.type!=X86_OP_MEM: return None
        a = self.addr_expr(op)
        if a is None: return None
        if op.size==4: return f'(double)mem_rf32(c, {a})'
        if op.size==8: return f'mem_rf64(c, {a})'
        if op.size==2: return f'(double)(int16_t)mem_r16(c, {a})'
        return None
    def lift_x87(self, ins):
        m, ops = ins.mnemonic, ins.operands
        consts = {'fldz':'0.0','fld1':'1.0','fldpi':'3.141592653589793',
                  'fldl2t':'3.321928094887362','fldl2e':'1.4426950408889634',
                  'fldlg2':'0.3010299956639812','fldln2':'0.6931471805599453'}
        if m in consts:
            return [f'ac4_fpush(c, {consts[m]});']
        if m in ('fninit','finit'):
            return ['c->x87_top = 0;', 'c->x87_cw = 0x037f;', 'c->x87_sw = 0;']
        if m in ('fnclex','fclex'):
            return ['c->x87_sw &= ~0x80ff;']
        if m == 'fld' and len(ops)==1:
            i = self.st_idx(ops[0])
            if i is not None: return [f'ac4_fpush(c, ac4_st(c,{i}));']
            s = self.x87_mem_src(ops[0])
            return [f'ac4_fpush(c, {s});'] if s else None
        if m == 'fild' and len(ops)==1 and ops[0].type==X86_OP_MEM:
            a = self.addr_expr(ops[0])
            if a is None: return None
            if ops[0].size==2: return [f'ac4_fpush(c, (double)(int16_t)mem_r16(c, {a}));']
            if ops[0].size==4: return [f'ac4_fpush(c, (double)(int32_t)mem_r32(c, {a}));']
            if ops[0].size==8: return [f'ac4_fpush(c, (double)(int64_t)mem_r64(c, {a}));']
            return None
        if m in ('fst','fstp') and len(ops)==1:
            pop = (m=='fstp')
            i = self.st_idx(ops[0])
            if i is not None:
                lines = [f'ac4_st_set(c,{i}, ac4_st(c,0));']
                if pop: lines.append('ac4_fpop(c);')
                return lines
            if ops[0].type==X86_OP_MEM:
                a = self.addr_expr(ops[0])
                if a is None: return None
                if ops[0].size==4: lines = [f'mem_wf32(c, {a}, (float)ac4_st(c,0));']
                elif ops[0].size==8: lines = [f'mem_wf64(c, {a}, ac4_st(c,0));']
                else: return None
                if pop: lines.append('ac4_fpop(c);')
                return lines
            return None
        if m in ('fist','fistp') and len(ops)==1 and ops[0].type==X86_OP_MEM:
            a = self.addr_expr(ops[0])
            if a is None: return None
            v = 'ac4_cvttsd2si(__builtin_rint(ac4_st(c,0)))'
            if ops[0].size==2: lines = [f'mem_w16(c, {a}, (uint16_t){v});']
            elif ops[0].size==4: lines = [f'mem_w32(c, {a}, (uint32_t){v});']
            elif ops[0].size==8: lines = [f'mem_w64(c, {a}, (uint64_t)(int64_t)__builtin_rint(ac4_st(c,0)));']
            else: return None
            if m=='fistp': lines.append('ac4_fpop(c);')
            return lines
        if m == 'fxch':
            i = self.st_idx(ops[-1]) if ops else 1
            if i is None: i = 1
            t = self.fresh()
            return [f'double {t} = ac4_st(c,0);', f'ac4_st_set(c,0, ac4_st(c,{i}));',
                    f'ac4_st_set(c,{i}, {t});']
        if m == 'fchs': return ['ac4_st_set(c,0, -ac4_st(c,0));']
        if m == 'fabs': return ['ac4_st_set(c,0, __builtin_fabs(ac4_st(c,0)));']
        if m == 'fsqrt': return ['ac4_st_set(c,0, __builtin_sqrt(ac4_st(c,0)));']
        # arithmetic: fadd/fsub/fmul/fdiv (+r reverse, +p pop-to-st(i))
        base = m.rstrip('p')
        rev = base.endswith('r')
        if rev: base = base[:-1]
        if base in ('fadd','fsub','fmul','fdiv'):
            oper = {'fadd':'+','fsub':'-','fmul':'*','fdiv':'/'}[base]
            pop = m.endswith('p')
            # memory form: st0 = st0 op mem
            if len(ops)==1 and ops[0].type==X86_OP_MEM and not pop:
                s = self.x87_mem_src(ops[0])
                if s is None: return None
                if rev: return [f'ac4_st_set(c,0, ({s}) {oper} ac4_st(c,0));']
                return [f'ac4_st_set(c,0, ac4_st(c,0) {oper} ({s}));']
            # register form
            idx = None; dest0 = True
            if len(ops)==1:
                idx = self.st_idx(ops[0]); dest0 = not pop
            elif len(ops)==2:
                a0, a1 = self.st_idx(ops[0]), self.st_idx(ops[1])
                if a0 is None or a1 is None: return None
                idx = a1; dest0 = (a0==0)
                if pop and a0!=0: dest0 = False
            if idx is None: return None
            if pop:
                # st(idx) = st(idx) op st(0) (reversed for r forms), then pop
                if rev:
                    lines = [f'ac4_st_set(c,{idx}, ac4_st(c,0) {oper} ac4_st(c,{idx}));']
                else:
                    lines = [f'ac4_st_set(c,{idx}, ac4_st(c,{idx}) {oper} ac4_st(c,0));']
                lines.append('ac4_fpop(c);')
                return lines
            if dest0:
                if rev: return [f'ac4_st_set(c,0, ac4_st(c,{idx}) {oper} ac4_st(c,0));']
                return [f'ac4_st_set(c,0, ac4_st(c,0) {oper} ac4_st(c,{idx}));']
            if rev: return [f'ac4_st_set(c,{idx}, ac4_st(c,0) {oper} ac4_st(c,{idx}));']
            return [f'ac4_st_set(c,{idx}, ac4_st(c,{idx}) {oper} ac4_st(c,0));']
        if m in ('fcom','fcomp','fucom','fucomp','ftst'):
            if m=='ftst':
                src = '0.0'; pop = False
            elif len(ops)==1 and self.st_idx(ops[0]) is not None:
                src = f'ac4_st(c,{self.st_idx(ops[0])})'; pop = m.endswith('p')
            elif len(ops)==1:
                src = self.x87_mem_src(ops[0]); pop = m.endswith('p')
                if src is None: return None
            else:
                return None
            t = self.fresh()
            lines = [f'double {t} = {src};',
                     'c->x87_sw &= ~0x4500;',
                     f'if(ac4_st(c,0)!=ac4_st(c,0) || {t}!={t}) c->x87_sw |= 0x4500;',
                     f'else if(ac4_st(c,0) < {t}) c->x87_sw |= 0x0100;',
                     f'else if(ac4_st(c,0) == {t}) c->x87_sw |= 0x4000;']
            if pop: lines.append('ac4_fpop(c);')
            return lines
        if m in ('fucomip','fcomip') and len(ops)>=1:
            i = self.st_idx(ops[-1])
            if i is None: return None
            return [f'c->eflags = ac4_flags_fucomip(c->eflags, ac4_st(c,0), ac4_st(c,{i}));',
                    'ac4_fpop(c);']
        if m in ('fnstsw','fstsw') and len(ops)==1:
            if ops[0].type==X86_OP_REG and ops[0].reg==X86_REG_AX:
                return ['c->eax = ac4_set_lo16(c->eax, c->x87_sw);']
            if ops[0].type==X86_OP_MEM:
                a = self.addr_expr(ops[0])
                return [f'mem_w16(c, {a}, c->x87_sw);'] if a else None
            return None
        if m == 'sahf':
            return ['{ uint32_t ah = ac4_get_hi8(c->eax);',
                    '  c->eflags = (c->eflags & ~(FL_SF|FL_ZF|FL_AF|FL_PF|FL_CF)) | (ah & (FL_SF|FL_ZF|FL_AF|FL_PF|FL_CF)); }']
        if m == 'fldcw' and len(ops)==1 and ops[0].type==X86_OP_MEM:
            a = self.addr_expr(ops[0])
            return [f'c->x87_cw = mem_r16(c, {a});'] if a else None
        if m in ('fnstcw','fstcw') and len(ops)==1 and ops[0].type==X86_OP_MEM:
            a = self.addr_expr(ops[0])
            return [f'mem_w16(c, {a}, c->x87_cw);'] if a else None
        return None

    def lift_atomic(self, ins):
        m, ops = ins.mnemonic, ins.operands
        if m in ('lock xadd','xadd') and len(ops)==2 and ops[0].type==X86_OP_MEM and ops[0].size==4:
            a = self.addr_expr(ops[0]); src = self.op_read(ops[1])
            if a is None or src is None: return None
            ta, tv, told = self.fresh(), self.fresh(), self.fresh()
            w = self.op_write(ops[1], told)
            if w is None: return None
            return [f'uint32_t {ta} = {a};', f'uint32_t {tv} = {src};',
                    f'uint32_t {told} = ac4_atomic_xadd32(c, {ta}, {tv});',
                    f'c->eflags = ac4_flags_add(c->eflags, {told}, {tv}, {told}+{tv}, 4);', w]
        if m in ('lock cmpxchg','cmpxchg') and len(ops)==2 and ops[0].type==X86_OP_MEM and ops[0].size==4:
            a = self.addr_expr(ops[0]); src = self.op_read(ops[1])
            if a is None or src is None: return None
            ta, texp = self.fresh(), self.fresh()
            return [f'uint32_t {ta} = {a};', f'uint32_t {texp} = c->eax;',
                    f'if(ac4_atomic_cmpxchg32(c, {ta}, &{texp}, {src})){{',
                    f'  c->eflags = ac4_flags_sub(c->eflags, c->eax, c->eax, 0, 4);',
                    f'}} else {{',
                    f'  c->eflags = ac4_flags_sub(c->eflags, c->eax, {texp}, c->eax-{texp}, 4);',
                    f'  c->eax = {texp};', '}']
        # lock add/sub/inc/dec/and/or/xor on dword memory
        lm = m[5:] if m.startswith('lock ') else None
        if lm in ('add','sub','and','or','xor') and len(ops)==2 and ops[0].type==X86_OP_MEM and ops[0].size==4:
            a = self.addr_expr(ops[0]); src = self.op_read(ops[1])
            if a is None or src is None: return None
            fn = {'add':'__atomic_fetch_add','sub':'__atomic_fetch_sub','and':'__atomic_fetch_and',
                  'or':'__atomic_fetch_or','xor':'__atomic_fetch_xor'}[lm]
            ta, tv, told = self.fresh(), self.fresh(), self.fresh()
            oper = {'add':'+','sub':'-','and':'&','or':'|','xor':'^'}[lm]
            flag = (f'c->eflags = ac4_flags_add(c->eflags,{told},{tv},{told}+{tv},4);' if lm=='add'
                    else f'c->eflags = ac4_flags_sub(c->eflags,{told},{tv},{told}-{tv},4);' if lm=='sub'
                    else f'c->eflags = ac4_flags_logic(c->eflags,{told}{oper}{tv},4);')
            return [f'uint32_t {ta} = {a};', f'uint32_t {tv} = {src};',
                    f'uint32_t {told} = {fn}((uint32_t*)(c->mem+{ta}), {tv}, __ATOMIC_SEQ_CST);', flag]
        if lm in ('inc','dec') and len(ops)==1 and ops[0].type==X86_OP_MEM and ops[0].size==4:
            a = self.addr_expr(ops[0])
            if a is None: return None
            fn = '__atomic_fetch_add' if lm=='inc' else '__atomic_fetch_sub'
            ta, told = self.fresh(), self.fresh()
            return [f'uint32_t {ta} = {a};',
                    f'uint32_t {told} = {fn}((uint32_t*)(c->mem+{ta}), 1, __ATOMIC_SEQ_CST);',
                    f'c->eflags = ac4_flags_incdec(c->eflags,{told},{told}{"+" if lm=="inc" else "-"}1,4,{1 if lm=="inc" else 0});']
        return None

'''

anchor = "    def lift_insn(self, ins, labels):"
assert anchor in src
src = src.replace(anchor, helpers + anchor, 1)

dispatch = """        m = ins.mnemonic
        ops = ins.operands
        va = ins.address
        if m.startswith(('movaps','movups','movapd','movupd','movdqa','movdqu','movss','movsd',
                         'movq','movd','addp','subp','mulp','divp','adds','subs','muls','divs',
                         'minp','maxp','mins','maxs','sqrt','xorps','xorpd','pxor','andps','andpd',
                         'pand','orps','orpd','por','andnp','padd','psub','shufps','pshufd',
                         'unpck','movhlps','movlhps','movmskps','comis','ucomis','cvt','ldmxcsr','stmxcsr')):
            r = self.lift_sse(ins)
            if r is not None: return r
        if m.startswith('f') or m == 'sahf':
            r = self.lift_x87(ins)
            if r is not None: return r
        if m.startswith('lock ') or m in ('xadd','cmpxchg'):
            r = self.lift_atomic(ins)
            if r is not None: return r
"""
old = """        m = ins.mnemonic
        ops = ins.operands
        va = ins.address
"""
assert old in src
src = src.replace(old, dispatch, 1)
src = src.replace('"""AC4 x86 -> C lifter (phase 1 core).', '"""AC4 x86 -> C lifter (phase 2: integer + SSE + x87 + atomics).')
p.write_text(src)
print('patched', len(src))
