#!/usr/bin/env python3
"""DXBC (SM4/5) -> MSL translator, Phase 10 Track B start.

Offline pre-translation only: DXBC captured from the game's own
Create*Shader calls (build/shaders/*.dxbc, local/private) becomes MSL
text; Metal pipelines are baked on-device at first launch. No Vulkan /
DXVK / MoltenVK anywhere in this path.

Honesty rules (same as the CPU lifter):
  * Unsupported opcode / operand form => counted marker comment in the
    generated MSL plus a zeroed destination, never silent wrong output.
  * Translated-but-approximate mappings (sample_c_lz LOD, coarse/fine
    derivatives, min-precision, structured-buffer stride packing, ...)
    are recorded as per-shader "caveats", separate from unsupported.
  * GS/HS/DS have no Metal equivalent: body is emitted into a plain
    function with stage markers and the shader never counts as fully
    translated. CS is emitted as a kernel (basic UAV/TGSM subset).
  * There is no Metal compiler on this box: output is compilable-shaped
    MSL checked by structure only, NOT compile-verified.

Usage:
  dxbc2msl.py <file.dxbc> [-o out.metal]     one shader (stdout default)
  dxbc2msl.py <dir> --coverage <report.txt> [--samples <dir>]
"""
import argparse, collections, math, os, re, statistics, struct, sys

# ---------------------------------------------------------------- opcodes
OPCODE_NAMES = {
 0:'add',1:'and',2:'break',3:'breakc',4:'call',5:'callc',6:'case',
 7:'continue',8:'continuec',9:'cut',10:'default',11:'deriv_rtx',
 12:'deriv_rty',13:'discard',14:'div',15:'dp2',16:'dp3',17:'dp4',
 18:'else',19:'emit',20:'emitthencut',21:'endif',22:'endloop',
 23:'endswitch',24:'eq',25:'exp',26:'frc',27:'ftoi',28:'ftou',29:'ge',
 30:'iadd',31:'if',32:'ieq',33:'ige',34:'ilt',35:'imad',36:'imax',
 37:'imin',38:'imul',39:'ine',40:'ineg',41:'ishl',42:'ishr',43:'itof',
 44:'label',45:'ld',46:'ld_ms',47:'log',48:'loop',49:'lt',50:'mad',
 51:'min',52:'max',53:'customdata',54:'mov',55:'movc',56:'mul',57:'ne',
 58:'nop',59:'not',60:'or',61:'resinfo',62:'ret',63:'retc',
 64:'round_ne',65:'round_ni',66:'round_pi',67:'round_z',68:'rsq',
 69:'sample',70:'sample_c',71:'sample_c_lz',72:'sample_l',73:'sample_d',
 74:'sample_b',75:'sqrt',76:'switch',77:'sincos',78:'udiv',79:'ult',
 80:'uge',81:'umul',82:'umad',83:'umax',84:'umin',85:'ushr',86:'utof',
 87:'xor',88:'dcl_resource',89:'dcl_constantbuffer',90:'dcl_sampler',
 91:'dcl_indexrange',92:'dcl_gs_output_primitive_topology',
 93:'dcl_gs_input_primitive',94:'dcl_max_output_vertex_count',
 95:'dcl_input',96:'dcl_input_sgv',97:'dcl_input_siv',98:'dcl_input_ps',
 99:'dcl_input_ps_sgv',100:'dcl_input_ps_siv',101:'dcl_output',
 102:'dcl_output_sgv',103:'dcl_output_siv',104:'dcl_temps',
 105:'dcl_indexable_temp',106:'dcl_global_flags',108:'lod',109:'gather4',
 110:'sample_pos',111:'sample_info',113:'hs_decls',
 114:'hs_control_point_phase',115:'hs_fork_phase',116:'hs_join_phase',
 117:'emit_stream',118:'cut_stream',119:'emitthencut_stream',
 120:'interface_call',121:'bufinfo',122:'deriv_rtx_coarse',
 123:'deriv_rtx_fine',124:'deriv_rty_coarse',125:'deriv_rty_fine',
 126:'gather4_c',127:'gather4_po',128:'gather4_po_c',129:'rcp',
 130:'f32tof16',131:'f16tof32',132:'uaddc',133:'usubb',134:'countbits',
 135:'firstbit_hi',136:'firstbit_lo',137:'firstbit_shi',138:'ubfe',
 139:'ibfe',140:'bfi',141:'bfrev',142:'swapc',143:'dcl_stream',
 144:'dcl_function_body',145:'dcl_function_table',146:'dcl_interface',
 147:'dcl_input_control_point_count',148:'dcl_output_control_point_count',
 149:'dcl_tessellator_domain',150:'dcl_tessellator_partitioning',
 151:'dcl_tessellator_output_primitive',152:'dcl_hs_max_tessellation_factor',
 153:'dcl_hs_fork_phase_instance_count',154:'dcl_hs_join_phase_instance_count',
 155:'dcl_thread_group',156:'dcl_uav_typed',157:'dcl_uav_raw',
 158:'dcl_uav_structured',159:'dcl_tgsm_raw',160:'dcl_tgsm_structured',
 161:'dcl_resource_raw',162:'dcl_resource_structured',163:'ld_uav_typed',
 164:'store_uav_typed',165:'ld_raw',166:'store_raw',167:'ld_structured',
 168:'store_structured',169:'atomic_and',170:'atomic_or',171:'atomic_xor',
 172:'atomic_cmp_store',173:'atomic_iadd',174:'atomic_imax',
 175:'atomic_imin',176:'atomic_umax',177:'atomic_umin',
 178:'imm_atomic_alloc',179:'imm_atomic_consume',180:'imm_atomic_iadd',
 181:'imm_atomic_and',182:'imm_atomic_or',183:'imm_atomic_xor',
 184:'imm_atomic_exch',185:'imm_atomic_cmp_exch',186:'imm_atomic_imax',
 187:'imm_atomic_imin',188:'imm_atomic_umax',189:'imm_atomic_umin',
 190:'sync',191:'dadd',192:'dmax',193:'dmin',194:'dmul',195:'deq',
 196:'dge',197:'dlt',198:'dne',199:'dmov',200:'dmovc',201:'dtof',
 202:'ftod',203:'eval_snapped',204:'eval_sample_index',205:'eval_centroid',
 206:'dcl_gs_instance_count',207:'abort',208:'debug_break',210:'ddiv',
 211:'dfma',212:'drcp',213:'msad',214:'dtoi',215:'dtou',216:'itod',
 217:'utod',
}
# operand counts (dest+src as stored); declarations handled separately
OPERAND_COUNT = {}
for _n in ('break continue cut default else emit emitthencut endif endloop '
           'endswitch loop nop ret hs_decls hs_control_point_phase '
           'hs_fork_phase hs_join_phase sync abort debug_break').split():
    OPERAND_COUNT[_n] = 0
for _n in ('breakc call case continuec discard if label retc switch '
           'emit_stream cut_stream emitthencut_stream').split():
    OPERAND_COUNT[_n] = 1
for _n in ('deriv_rtx deriv_rty deriv_rtx_coarse deriv_rtx_fine '
           'deriv_rty_coarse deriv_rty_fine exp frc ftoi ftou ineg itof '
           'log mov not round_ne round_ni round_pi round_z rsq sqrt '
           'utof rcp f32tof16 f16tof32 countbits firstbit_hi firstbit_lo '
           'firstbit_shi bfrev bufinfo').split():
    OPERAND_COUNT[_n] = 2
for _n in ('add and callc div dp2 dp3 dp4 eq ge iadd ieq ige ilt imax '
           'imin imul ine ishl ishr ld lt max min mul ne or resinfo '
           'udiv uge ult umax umin umul ushr xor ld_raw ld_uav_typed').split():
    OPERAND_COUNT[_n] = 3
for _n in ('imad mad movc sample gather4 ld_ms lod ld_structured '
           'imul udiv umul store_structured').split():
    OPERAND_COUNT[_n] = 4
for _n in ('sample_c sample_c_lz sample_l sample_b '
           'gather4_c gather4_po').split():
    OPERAND_COUNT[_n] = 5
OPERAND_COUNT['sample_d'] = 6
OPERAND_COUNT['gather4_po_c'] = 6
for _n in ('store_uav_typed store_raw atomic_and atomic_or atomic_xor '
           'atomic_iadd atomic_imax atomic_imin atomic_umax '
           'atomic_umin sample_pos').split():
    OPERAND_COUNT[_n] = 3
OPERAND_COUNT['atomic_cmp_store'] = 4
OPERAND_COUNT['sample_info'] = 2
for _n in ('uaddc usubb ubfe ibfe msad').split():
    OPERAND_COUNT[_n] = 4
OPERAND_COUNT['bfi'] = 5
OPERAND_COUNT['sincos'] = 3
OPERAND_COUNT['umad'] = 4
for _n in ('imm_atomic_iadd imm_atomic_and imm_atomic_or imm_atomic_xor '
           'imm_atomic_exch imm_atomic_imax imm_atomic_imin '
           'imm_atomic_umax imm_atomic_umin').split():
    OPERAND_COUNT[_n] = 4
OPERAND_COUNT['imm_atomic_cmp_exch'] = 5
OPERAND_COUNT['swapc'] = 5

# declaration: (operand count, payload dword count after operands)
DECL_SHAPE = {
 'dcl_resource': (1,1), 'dcl_constantbuffer': (1,0), 'dcl_sampler': (1,0),
 'dcl_indexrange': (1,1), 'dcl_gs_output_primitive_topology': (0,0),
 'dcl_gs_input_primitive': (0,0), 'dcl_max_output_vertex_count': (0,1),
 'dcl_input': (1,0), 'dcl_input_sgv': (1,1), 'dcl_input_siv': (1,1),
 'dcl_input_ps': (1,0), 'dcl_input_ps_sgv': (1,1), 'dcl_input_ps_siv': (1,1),
 'dcl_output': (1,0), 'dcl_output_sgv': (1,1), 'dcl_output_siv': (1,1),
 'dcl_temps': (0,1), 'dcl_indexable_temp': (0,3), 'dcl_global_flags': (0,0),
 'dcl_stream': (1,0), 'dcl_input_control_point_count': (0,0),
 'dcl_output_control_point_count': (0,0), 'dcl_tessellator_domain': (0,0),
 'dcl_tessellator_partitioning': (0,0),
 'dcl_tessellator_output_primitive': (0,0),
 'dcl_hs_max_tessellation_factor': (0,1),
 'dcl_hs_fork_phase_instance_count': (0,1),
 'dcl_hs_join_phase_instance_count': (0,1), 'dcl_thread_group': (0,3),
 'dcl_uav_typed': (1,1), 'dcl_uav_raw': (1,0), 'dcl_uav_structured': (1,1),
 'dcl_tgsm_raw': (1,1), 'dcl_tgsm_structured': (1,2),
 'dcl_resource_raw': (1,0), 'dcl_resource_structured': (1,1),
 'dcl_gs_instance_count': (0,1),
}
OPERAND_TYPES = {
 0:'temp',1:'input',2:'output',3:'indexable_temp',4:'immediate32',
 5:'immediate64',6:'sampler',7:'resource',8:'constant_buffer',
 9:'immediate_constant_buffer',10:'label',11:'input_primitive_id',
 12:'output_depth',13:'null',14:'rasterizer',15:'output_coverage_mask',
 16:'stream',17:'function_body',18:'function_table',19:'interface',
 20:'function_input',21:'function_output',22:'output_control_point_id',
 23:'input_fork_instance_id',24:'input_join_instance_id',
 25:'input_control_point',26:'output_control_point',
 27:'input_patch_constant',28:'input_domain_point',29:'this_pointer',
 30:'uav',31:'tgsm',32:'input_thread_id',33:'input_thread_group_id',
 34:'input_thread_id_in_group',35:'input_coverage_mask',
 36:'input_thread_id_in_group_flattened',37:'input_gs_instance_id',
 38:'output_depth_greater_equal',39:'output_depth_less_equal',
 40:'cycle_counter',41:'output_stencil_ref',
}
STAGES = {0:'ps',1:'vs',2:'gs',3:'hs',4:'ds',5:'cs'}
SYSVAL = {0:'undefined',1:'position',2:'clip_distance',3:'cull_distance',
 4:'render_target_array_index',5:'viewport_array_index',6:'vertex_id',
 7:'primitive_id',8:'instance_id',9:'is_front_face',10:'sample_index',
 11:'final_quad_edge_tessfactor',12:'final_quad_inside_tessfactor',
 13:'final_tri_edge_tessfactor',14:'final_tri_inside_tessfactor',
 15:'final_line_detail_tessfactor',16:'final_line_density_tessfactor'}
RESOURCE_DIM = {0:'unknown',1:'buffer',2:'texture1d',3:'texture2d',
 4:'texture2dms',5:'texture3d',6:'texturecube',7:'texture1darray',
 8:'texture2darray',9:'texture2dmsarray',10:'texturecubearray',
 11:'buffer_ex',12:'structured_buffer'}
RETURN_TYPE = {0:'na',1:'unorm',2:'snorm',3:'sint',4:'uint',5:'float',
 6:'mixed',7:'double',8:'continued'}

class Operand:
    __slots__ = ('type','components','selection','mask','swizzle',
                 'indices','immediate','modifier','precision','token')
    def __init__(self):
        self.indices = []      # list of (imm_or_None, relative_Operand_or_None)
        self.immediate = []    # raw dwords
        self.modifier = 0; self.precision = 0
    @property
    def type_name(self): return OPERAND_TYPES.get(self.type, 'type%d' % self.type)
    def reg(self):
        return self.indices[0][0] if self.indices else None

class Instruction:
    __slots__ = ('op','name','token','ext','operands','payload','words')
    @property
    def saturate(self): return bool(self.token & 0x2000)
    @property
    def test_nz(self): return bool(self.token & 0x40000)

class Shader:
    pass

def _cstr(body, off):
    if off is None or off < 0 or off >= len(body): return ''
    end = body.find(b'\0', off)
    if end < 0: end = len(body)
    return body[off:end].decode('latin1')

def parse_signature(fourcc, body):
    """ISGN/OSGN/PCSG: 24B entries. OSG5: 28B (stream first).
       ISG1/OSG1/PSG1: 32B (stream + min-precision)."""
    if len(body) < 8: return []
    count = struct.unpack_from('<I', body, 0)[0]
    entry_size = {'OSG5':28,'ISG1':32,'OSG1':32,'PSG1':32}.get(fourcc, 24)
    out = []
    for i in range(count):
        off = 8 + i*entry_size
        if off + entry_size > len(body): break
        w = struct.unpack_from('<%dI' % (entry_size//4), body, off)
        if entry_size == 24:
            stream, name_off, sem, sysv, comp, reg, maskd = 0, w[0], w[1], w[2], w[3], w[4], w[5]
        else:
            stream, name_off, sem, sysv, comp, reg, maskd = w[0], w[1], w[2], w[3], w[4], w[5], w[6]
        out.append(dict(stream=stream, name=_cstr(body, name_off),
                        semantic_index=sem, system_value=sysv,
                        component_type=comp, register=reg,
                        mask=maskd & 0xff, rw_mask=(maskd >> 8) & 0xff))
    return out

def parse_rdef(body):
    """Best-effort RDEF: bindings + constant-buffer headers (names/sizes).
       Every offset validated; garbage yields empty lists, never a crash."""
    r = dict(bindings=[], cbuffers=[], creator='', flags=0)
    if len(body) < 28: return r
    try:
        ncb, cb_off, nbind, bind_off, ver, flags, creator_off = \
            struct.unpack_from('<7I', body, 0)
        r['flags'] = flags; r['creator'] = _cstr(body, creator_off)
        for i in range(min(nbind, 512)):
            off = bind_off + i*32
            if off + 32 > len(body): break
            name_off, typ, ret, dim, nsamp, point, count, bflags = \
                struct.unpack_from('<8I', body, off)
            r['bindings'].append(dict(name=_cstr(body, name_off), type=typ,
                return_type=ret, dimension=dim, num_samples=nsamp,
                bind_point=point, bind_count=count, flags=bflags))
        for i in range(min(ncb, 512)):
            off = cb_off + i*24
            if off + 24 > len(body): break
            name_off, nvar, var_off, size, cflags, ctype = \
                struct.unpack_from('<6I', body, off)
            r['cbuffers'].append(dict(name=_cstr(body, name_off),
                variables=nvar, size=size, flags=cflags, type=ctype))
    except struct.error:
        pass
    return r

def decode_operand(words, pos):
    tok = words[pos]; pos += 1
    o = Operand(); o.token = tok
    o.components = (0,1,4,4)[tok & 3]
    o.selection = (tok >> 2) & 3
    o.mask = (tok >> 4) & 0xf
    o.swizzle = [(tok >> (4+2*i)) & 3 for i in range(4)]
    o.type = (tok >> 12) & 0xff
    if tok >> 31:  # extended operand tokens
        while pos < len(words):
            e = words[pos]; pos += 1
            et = e & 0x3f
            if et == 1: o.modifier = (e >> 6) & 0xff
            elif et == 2: o.precision = (e >> 6) & 0x1f
            if not (e >> 31): break
    if o.type in (4, 5):  # immediate32 / immediate64
        n = o.components * (2 if o.type == 5 else 1)
        o.immediate = list(words[pos:pos+n]); pos += n
        return o, pos
    ndim = (tok >> 20) & 3
    for k in range(ndim):
        rep = (tok >> (22 + 3*k)) & 7
        imm = None; rel = None
        if rep in (0, 3):
            imm = words[pos]; pos += 1
        elif rep in (1, 4):
            imm = words[pos] | (words[pos+1] << 32); pos += 2
        if rep in (2, 3, 4):
            rel, pos = decode_operand(words, pos)
        o.indices.append((imm, rel))
    return o, pos

def decode_program(body):
    """SHDR/SHEX body -> (stage, major, minor, [Instruction], errors)"""
    ver, length = struct.unpack_from('<II', body, 0)
    stage = STAGES.get((ver >> 16) & 0xffff, 'ps')
    major, minor = (ver >> 4) & 0xf, ver & 0xf
    words = list(struct.unpack_from('<%dI' % min(length, len(body)//4), body, 0))
    insns, errors = [], []
    p = 2
    while p < len(words):
        tok = words[p]; op = tok & 0x7ff; ln = (tok >> 24) & 0x7f
        name = OPCODE_NAMES.get(op, 'op%d' % op)
        if name == 'customdata':
            ln = words[p+1] if p+1 < len(words) else 0
        if ln == 0 or p + ln > len(words):
            errors.append('bad instruction length %d at dword %d (op %s)' % (ln, p, name))
            break
        ins = Instruction(); ins.op = op; ins.name = name; ins.token = tok
        ins.words = words[p:p+ln]; ins.ext = []; ins.operands = []; ins.payload = []
        pos = p + 1
        if tok >> 31 and name != 'customdata':
            while pos < p + ln:
                e = words[pos]; pos += 1; ins.ext.append(e)
                if not (e >> 31): break
        if name == 'customdata':
            ins.payload = words[p+2:p+ln]
        elif name in DECL_SHAPE:
            nops, npay = DECL_SHAPE[name]
            try:
                for _ in range(nops):
                    o, pos = decode_operand(words, pos); ins.operands.append(o)
            except IndexError:
                errors.append('operand overrun in %s' % name)
            ins.payload = words[pos:p+ln]
            if len(ins.payload) != npay:
                errors.append('%s payload %d dwords, expected %d'
                              % (name, len(ins.payload), npay))
        elif name in OPERAND_COUNT:
            try:
                for _ in range(OPERAND_COUNT[name]):
                    o, pos = decode_operand(words, pos); ins.operands.append(o)
            except IndexError:
                errors.append('operand overrun in %s' % name)
            if pos != p + ln:
                errors.append('%s consumed %d of %d dwords' % (name, pos-p, ln))
                ins.payload = words[pos:p+ln]
        else:
            ins.payload = words[pos:p+ln]
        insns.append(ins); p += ln
    return stage, major, minor, insns, errors

def parse_dxbc(data, filename=''):
    if data[:4] != b'DXBC':
        raise ValueError('not a DXBC container')
    total, nchunks = struct.unpack_from('<II', data, 24)
    offsets = struct.unpack_from('<%dI' % nchunks, data, 32)
    sh = Shader(); sh.filename = filename; sh.size = len(data)
    sh.chunks = {}
    for o in offsets:
        four = data[o:o+4].decode('latin1')
        sz = struct.unpack_from('<I', data, o+4)[0]
        sh.chunks.setdefault(four, data[o+8:o+8+sz])
    sh.inputs = sh.outputs = sh.patch = []
    for four in ('ISGN','ISG1'):
        if four in sh.chunks: sh.inputs = parse_signature(four, sh.chunks[four])
    for four in ('OSGN','OSG5','OSG1'):
        if four in sh.chunks: sh.outputs = parse_signature(four, sh.chunks[four])
    for four in ('PCSG','PSG1'):
        if four in sh.chunks: sh.patch = parse_signature(four, sh.chunks[four])
    sh.rdef = parse_rdef(sh.chunks.get('RDEF', b''))
    prog = sh.chunks.get('SHEX') or sh.chunks.get('SHDR')
    if prog is None:
        raise ValueError('no SHDR/SHEX chunk')
    sh.stage, sh.major, sh.minor, sh.insns, sh.decode_errors = decode_program(prog)
    m = re.match(r'([0-9a-f]+)_([a-z]+)_(\d+)\.dxbc$', os.path.basename(filename))
    sh.fnv = m.group(1) if m else 'unknown'
    return sh

# ---------------------------------------------------------------- translator
COMP = 'xyzw'
def f32_literal(bits):
    v = struct.unpack('<f', struct.pack('<I', bits & 0xffffffff))[0]
    if math.isnan(v) or math.isinf(v):
        return 'as_type<float>(0x%08xu)' % (bits & 0xffffffff)
    s = repr(v)
    if 'e' not in s and '.' not in s: s += '.0'
    return s + 'f'
def i32_literal(bits):
    v = bits & 0xffffffff
    return str(v - 0x100000000 if v >= 0x80000000 else v)

class Translator:
    def __init__(self, sh):
        self.sh = sh
        self.unsupported = collections.Counter()
        self.caveats = collections.Counter()
        self.temps = 0
        self.indexable = {}      # reg -> (count, components)
        self.cbuffers = {}       # slot -> size (float4 count)
        self.resources = {}      # slot -> dict(dim, return_type, stride, kind)
        self.samplers = {}       # slot -> comparison bool
        self.uavs = {}           # slot -> dict(dim, return_type, stride, kind)
        self.tgsm = {}           # slot -> dict(kind, stride, count)
        self.inputs_decl = {}    # reg -> mask
        self.inputs_interp = {}  # reg -> interpolation mode (PS)
        self.outputs_decl = {}
        self.icb = []            # list of float4 dword tuples
        self.thread_group = None
        self.depth_resources = set()
        self._collect()

    # ---- declaration collection
    def _collect(self):
        for ins in self.sh.insns:
            n = ins.name
            if n == 'dcl_temps' and ins.payload:
                self.temps = max(self.temps, ins.payload[0])
            elif n == 'dcl_indexable_temp' and len(ins.payload) >= 3:
                self.indexable[ins.payload[0]] = (ins.payload[1], ins.payload[2])
            elif n == 'dcl_constantbuffer' and ins.operands:
                o = ins.operands[0]
                if len(o.indices) >= 2:
                    self.cbuffers[o.indices[0][0]] = o.indices[1][0]
            elif n in ('dcl_resource','dcl_resource_raw','dcl_resource_structured') and ins.operands:
                slot = ins.operands[0].reg()
                dim = (ins.token >> 11) & 0xf if n == 'dcl_resource' else 12
                ret = ins.payload[0] & 0xf if (n == 'dcl_resource' and ins.payload) else 5
                stride = ins.payload[0] if (n == 'dcl_resource_structured' and ins.payload) else 0
                samples = 0
                if dim == 4:  # texture2dms: sample count bit 17/18/19 = 2/4/8
                    for bit, cnt in ((17,2),(18,4),(19,8)):
                        if ins.token & (1 << bit): samples = cnt
                self.resources[slot] = dict(dim=dim, return_type=ret,
                    stride=stride, kind=n.replace('dcl_',''), samples=samples)
            elif n == 'dcl_sampler' and ins.operands:
                self.samplers[ins.operands[0].reg()] = bool(ins.token & 0x800)
            elif n in ('dcl_uav_typed','dcl_uav_raw','dcl_uav_structured') and ins.operands:
                slot = ins.operands[0].reg()
                dim = (ins.token >> 11) & 0xf if n == 'dcl_uav_typed' else 12
                ret = ins.payload[0] & 0xf if (n == 'dcl_uav_typed' and ins.payload) else 5
                stride = ins.payload[0] if (n == 'dcl_uav_structured' and ins.payload) else 0
                self.uavs[slot] = dict(dim=dim, return_type=ret, stride=stride,
                                       kind=n.replace('dcl_',''))
            elif n in ('dcl_tgsm_raw','dcl_tgsm_structured') and ins.operands:
                slot = ins.operands[0].reg()
                if n == 'dcl_tgsm_raw':
                    self.tgsm[slot] = dict(kind='raw', stride=16,
                                           count=max(1, (ins.payload[0] if ins.payload else 16)//16),
                                           bytes=ins.payload[0] if ins.payload else 16)
                else:
                    _st = ins.payload[0] if ins.payload else 16
                    _ct = ins.payload[1] if len(ins.payload) > 1 else 1
                    self.tgsm[slot] = dict(kind='structured',
                        stride=_st, count=_ct, bytes=_st * _ct)
            elif n.startswith('dcl_input') and 'control_point' not in n and ins.operands:
                o = ins.operands[0]
                if o.type == 1 and o.reg() is not None:
                    self.inputs_decl[o.reg()] = o.mask or 0xf
                    if n.startswith('dcl_input_ps'):
                        self.inputs_interp[o.reg()] = (ins.token >> 11) & 0xf
            elif n.startswith('dcl_output') and 'control_point' not in n and ins.operands:
                o = ins.operands[0]
                if o.type == 2 and o.reg() is not None:
                    self.outputs_decl[o.reg()] = o.mask or 0xf
            elif n == 'customdata':
                vals = ins.payload
                for i in range(0, len(vals) - 3, 4):
                    self.icb.append(tuple(vals[i:i+4]))
            elif n == 'dcl_thread_group' and len(ins.payload) >= 3:
                self.thread_group = tuple(ins.payload[:3])
            elif n in ('sample_c','sample_c_lz','gather4_c','gather4_po_c') \
                    and len(ins.operands) >= 4:
                # gather4_po_c: dest, coord, offset, resource, sampler, ref
                slot = ins.operands[3 if n == 'gather4_po_c' else 2].reg()
                if slot is not None: self.depth_resources.add(slot)
        for e in self.sh.inputs + self.sh.outputs:
            # Phase 72: VS integer inputs are exact now (int4/uint4
            # attribute + as_type<float4> at entry); only integer
            # varyings/outputs remain float4-carried.
            if e in self.sh.inputs and self.sh.stage == 'vs':
                continue
            if e['component_type'] in (1, 2) and not e['system_value']:
                self.caveats['integer signature element %s%d carried in '
                             'float4 varying/attribute (runtime format must '
                             'match or bitcast)' % (e['name'], e['semantic_index'])] += 1
        # temps referenced but not declared (defensive; DXBC declares them)
        for ins in self.sh.insns:
            for o in ins.operands:
                if o.type == 0 and o.reg() is not None:
                    self.temps = max(self.temps, o.reg() + 1)

    # ---- operand -> expression (always float4 / int4 / uint4 shaped)
    def _index_expr(self, idx):
        imm, rel = idx
        if rel is None:
            return str(imm)
        rel_e = self.src_int_component(rel)
        if imm:
            return '(%s + %d)' % (rel_e, imm)
        return rel_e

    def _clamped_index(self, idx, size):
        # 0.95: D3D11 OOB CB/icb/indexable read returns 0;
        # Metal faults (GPU page fault every ~6 presents in
        # scene, skinning bone index from vertex data).
        # Clamp dynamic index into declared size.
        imm, rel = idx
        if rel is None or not size or size < 1:
            return self._index_expr(idx)
        return 'clamp(%s, 0, %d)' % (self._index_expr(idx), size - 1)

    def src_int_component(self, o):
        """Scalar int expression for a relative-index operand."""
        e = self.src(o, 'int')
        return e + '.x' if not e.endswith(')') or True else e

    def _base(self, o):
        """Base float4 lvalue/expression for a register operand, or None."""
        t = o.type
        if t == 0:
            return 'r%d' % o.reg() if o.reg() is not None else None
        if t == 1:
            if len(o.indices) > 1 or o.reg() is None: return None
            return 'v%d' % o.reg()
        if t == 2:
            if len(o.indices) > 1 or o.reg() is None: return None
            return 'o%d' % o.reg()
        if t == 3:
            if len(o.indices) < 2: return None
            return 'x%d[%s]' % (o.indices[0][0], self._clamped_index(o.indices[1], self.indexable.get(o.indices[0][0], (0,0))[0]))
        if t == 8:  # cb[slot][index]
            if len(o.indices) < 2: return None
            return 'cb%d.v[%s]' % (o.indices[0][0], self._clamped_index(o.indices[1], self.cbuffers.get(o.indices[0][0], 0)))
        if t == 9:
            if not o.indices: return None
            return 'icb[%s]' % self._clamped_index(o.indices[0], len(self.icb))
        if t == 11: return 'float4(float(ac4_primitive_id))'
        if t == 12: return 'float4(oDepth)'
        if t == 25 or t == 26 or t == 27:  # control point / patch constant
            return None
        if t == 28: return 'vDomain'      # DS barycentric (stub function arg)
        if t == 32: return 'as_type<float4>(uint4(ac4_thread_id, 0u))'
        if t == 33: return 'as_type<float4>(uint4(ac4_thread_group_id, 0u))'
        if t == 34: return 'as_type<float4>(uint4(ac4_thread_id_in_group, 0u))'
        if t == 35: return 'float4(float(ac4_coverage))'
        if t == 36: return 'float4(float(ac4_thread_index_in_group))'
        if t == 22: return 'float4(float(ac4_control_point_id))'
        if t == 23: return 'float4(float(ac4_fork_instance_id))'
        return None

    def _select(self, base, o):
        if o.components == 1:
            c = COMP[o.swizzle[0]] if o.selection != 0 else COMP[(o.mask & -o.mask).bit_length()-1] if o.mask else 'x'
            return '%s.%s' % (base, c * 4)
        if o.selection == 1:  # swizzle
            return '%s.%s' % (base, ''.join(COMP[s] for s in o.swizzle))
        if o.selection == 2:  # select one
            return '%s.%s' % (base, COMP[o.swizzle[0]] * 4)
        # mask: present components in place, others zero
        if o.mask == 0xf: return base
        parts = ['%s.%s' % (base, COMP[i]) if (o.mask >> i) & 1 else '0.0f'
                 for i in range(4)]
        return 'float4(%s)' % ', '.join(parts)

    def src(self, o, kind='float'):
        """kind: float|int|uint -> vec4 expression string, or None."""
        if o.type == 4:  # immediate32
            vals = o.immediate or [0]
            if len(vals) == 1: vals = vals * 4
            if kind == 'float':
                e = 'float4(%s)' % ', '.join(f32_literal(v) for v in vals[:4])
            elif kind == 'int':
                e = 'int4(%s)' % ', '.join(i32_literal(v) for v in vals[:4])
            else:
                e = 'uint4(%s)' % ', '.join('%du' % (v & 0xffffffff) for v in vals[:4])
            if o.components == 1 and kind == 'float':
                pass  # already replicated
            return self._modifier(e, o, kind)
        if o.type == 5:  # immediate64: double bits, no MSL double on iOS
            self.caveats['immediate64 (double) approximated as float'] += 1
            vals = []
            for i in range(0, len(o.immediate) - 1, 2):
                d = struct.unpack('<d', struct.pack('<II', o.immediate[i],
                                                    o.immediate[i+1]))[0]
                vals.append(struct.unpack('<I', struct.pack('<f', d))[0])
            if len(vals) == 1: vals = vals * 4
            e = 'float4(%s)' % ', '.join(f32_literal(v) for v in (vals + [0]*4)[:4])
            return self._modifier(e, o, kind)
        base = self._base(o)
        if base is None:
            return None
        e = self._select(base, o)
        if kind == 'int':
            e = 'as_type<int4>(%s)' % e
        elif kind == 'uint':
            e = 'as_type<uint4>(%s)' % e
        if o.precision:
            self.caveats['min-precision operand ignored'] += 1
        return self._modifier(e, o, kind)

    def _modifier(self, e, o, kind):
        if o.modifier == 1:
            return '(-%s)' % e
        if o.modifier == 2:
            return 'abs(%s)' % e if kind == 'float' else e
        if o.modifier == 3:
            return '(-abs(%s))' % e if kind == 'float' else '(-%s)' % e
        return e

    def dest_mask(self, o):
        if o.components == 1:
            if o.selection == 2:
                return 1 << o.swizzle[0]
            return o.mask or 1
        return o.mask or 0xf

    def assign(self, o, expr, saturate=False):
        """Statement assigning float4 expr to dest operand; None if bad form."""
        if o.type == 13:  # null dest: evaluate for shape, discard
            return '(void)(%s);' % expr
        if saturate:
            expr = 'saturate(%s)' % expr
        if o.type == 12:
            return 'oDepth = (%s).x;' % expr
        if o.type == 15:
            return 'oCoverage = uint(as_type<int>(%s).x);' % expr
        if o.type == 38 or o.type == 39:
            self.caveats['depth greater/less-equal output as plain depth'] += 1
            return 'oDepth = (%s).x;' % expr
        if o.type == 41:
            return 'oStencil = uint(as_type<int>(%s).x);' % expr
        base = self._base(o)
        if base is None:
            return None
        mask = self.dest_mask(o)
        if mask == 0xf:
            return '%s = %s;' % (base, expr)
        comps = ''.join(COMP[i] for i in range(4) if (mask >> i) & 1)
        return '%s.%s = (%s).%s;' % (base, comps, expr, comps)

    def unsupported_stmt(self, ins, why=''):
        self.unsupported[ins.name] += 1
        marker = '/* UNSUPPORTED %s%s */' % (ins.name, (' ' + why) if why else '')
        # zero the destination when the first operand looks like one
        if ins.operands and ins.operands[0].type in (0,1,2,3,12,15):
            a = self.assign(ins.operands[0], 'float4(0.0f)')
            if a: return marker + ' ' + a
        return marker

    # ---- texture helpers
    def _tex_coord(self, dim, coord):
        if dim == 2: return '(%s).x' % coord
        if dim in (3, 4): return '(%s).xy' % coord
        if dim in (5, 6): return '(%s).xyz' % coord
        if dim == 7: return '(%s).x' % coord
        if dim == 8: return '(%s).xy' % coord
        if dim == 10: return '(%s).xyz' % coord
        return '(%s).xy' % coord

    def _sample_offset(self, ins):
        for e in ins.ext:
            if (e & 0x3f) == 1:
                def s4(v): return v - 16 if v >= 8 else v
                return (s4((e >> 9) & 0xf), s4((e >> 13) & 0xf),
                        s4((e >> 17) & 0xf))
        return None

    def _res_swizzle(self, operand, expr):
        """Phase 70 green root, exact: the DXBC resource operand
        swizzle permutes the sampled/loaded result (sample r0, uv,
        t1.yxzw, s1 => r0.y = texel.x). Ignoring it read cR as
        texel.y = 0 on the R8 Bink plane -> green disclaimer/
        logos/title/menu, while decode/upload/bind logs all
        proved chroma present (mean ~128, bound 640x360 R8).
        Census: 1495 sample/sample_l/ld/ld_ms + 470 resinfo
        insns in 395+ shaders carry non-identity swizzles.
        sample_c excluded: result is a splatted scalar. Gather
        resource swizzle permutes texels (round10, MS asm doc);
        the gathered channel is the sampler select_component."""
        if operand is None or operand.selection != 1:
            return expr
        sw = tuple(operand.swizzle)
        if sw == (0, 1, 2, 3):
            return expr
        return '(%s).%s' % (expr, ''.join(COMP[s] for s in sw))

    def _wrap_tex_result(self, expr, res):
        rt = res.get('return_type', 5) if res else 5
        if rt == 4: return 'as_type<float4>(uint4(%s))' % expr
        if rt == 3: return 'as_type<float4>(int4(%s))' % expr
        return expr

    def tex_sample(self, ins, mode):
        """mode: sample|sample_l|sample_b|sample_c|sample_c_lz|sample_d|
        gather4|gather4_c|gather4_po|gather4_po_c. Operand layouts:
        gather4_po[_c] inserts a programmable offset at operand 2,
        shifting resource/sampler[/ref] one slot later."""
        ops = ins.operands
        po = mode in ('gather4_po', 'gather4_po_c')
        ri = 3 if po else 2          # resource operand index
        coord = self.src(ops[1]); res_slot = ops[ri].reg()
        samp_slot = ops[ri + 1].reg()
        if coord is None or res_slot is None or samp_slot is None:
            return None
        res = self.resources.get(res_slot, dict(dim=3, return_type=5))
        dim = res.get('dim', 3)
        t, s = 't%d' % res_slot, 's%d' % samp_slot
        c = self._tex_coord(dim, coord)
        array_arg = ''
        if dim == 7: array_arg = ', uint((%s).y)' % coord
        elif dim == 8: array_arg = ', uint((%s).z)' % coord
        elif dim == 10: array_arg = ', uint((%s).w)' % coord
        off = self._sample_offset(ins)
        off_arg = ''
        if off and any(off):
            if dim in (5, 6, 10):
                off_arg = ', int3(%d, %d, %d)' % off
            elif dim == 2:
                off_arg = ', int(%d)' % off[0]
            else:
                off_arg = ', int2(%d, %d)' % off[:2]
        if mode in ('sample_c', 'sample_c_lz'):
            ref = self.src(ops[4])
            if ref is None: return None
            if mode == 'sample_c_lz':
                self.caveats['sample_c_lz: Metal sample_compare has no explicit '
                             'LOD; emitted plain sample_compare, runtime must '
                             'bind a lod-clamped (level 0) comparison sampler'] += 1
            # Phase 63: MSL sample_compare returns a scalar float, but
            # assign() selects dest-mask components off the result
            # (r5.w = (...).w), which does not compile on a scalar
            # ("member reference base type 'float' is not a structure").
            # DXBC sample_c writes the scalar to every masked dest
            # component, so splat it to float4 first.
            return 'float4(%s.sample_compare(%s, %s%s, (%s).x%s))' % (
                t, s, c, array_arg, ref, off_arg)
        if mode in ('gather4', 'gather4_c', 'gather4_po', 'gather4_po_c'):
            if po:
                poff = self.src(ops[2], 'int')
                if poff is None: return None
                # programmable offset replaces the immediate offset;
                # MSL gather offset is int2 (2d/depth2d only)
                off_arg = ', int2((%s).xy)' % poff
            # Round10 (MS gather4 asm): the RESOURCE swizzle permutes
            # the four gathered texels before dest write, exactly like
            # sample; the SAMPLER select_component picks the channel
            # gathered. Old code ignored both (census: 6 gather4 with
            # t.yxzw in 2 PS read texel order swapped; sampler select
            # is .x in all 52 census gathers, component arg emitted
            # only when non-x so census MSL stays byte-stable there).
            if mode in ('gather4_c', 'gather4_po_c'):
                ref = self.src(ops[ri + 2])
                if ref is None: return None
                # gather_compare returns float4 (one compare result
                # per gathered texel): no splat. Cube forms take no
                # offset argument in MSL.
                goff = '' if dim in (6, 10) else off_arg
                e = '%s.gather_compare(%s, %s%s, (%s).x%s)' % (
                    t, s, c, array_arg, ref, goff)
                return self._res_swizzle(ops[ri], e)
            samp_op = ops[ri + 1]
            comp = samp_op.swizzle[0] if samp_op.selection == 2 else 0
            comp_arg = ''
            if comp:
                if dim in (6, 10):
                    comp_arg = ', component::%s' % COMP[comp]
                else:
                    comp_arg = '%s, component::%s' % (
                        off_arg or ', int2(0, 0)', COMP[comp])
                    off_arg = ''
            e = '%s.gather(%s, %s%s%s%s)' % (t, s, c, array_arg,
                                             off_arg, comp_arg)
            return self._res_swizzle(ops[ri],
                                      self._wrap_tex_result(e, res))
        extra = ''
        if mode == 'sample_l':
            lod = self.src(ops[4])
            if lod is None: return None
            extra = ', level((%s).x)' % lod
        elif mode == 'sample_b':
            bias = self.src(ops[4])
            if bias is None: return None
            extra = ', bias((%s).x)' % bias
        elif mode == 'sample_d':
            gx, gy = self.src(ops[4]), self.src(ops[5]) if len(ops) > 5 else None
            if gx is None or gy is None: return None
            extra = ', gradient2d((%s).xy, (%s).xy)' % (gx, gy)
            self.caveats['sample_d gradient assumed 2d'] += 1
        e = '%s.sample(%s, %s%s%s%s)' % (t, s, c, array_arg, extra, off_arg)
        # depth texture sampled normally returns float; widen
        if res_slot in self.depth_resources:
            e = 'float4(%s, 0.0f, 0.0f, 1.0f)' % e
            return self._res_swizzle(ops[ri], e)
        return self._res_swizzle(ops[ri],
                                  self._wrap_tex_result(e, res))

    def tex_load(self, ins, ms=False):
        ops = ins.operands
        coord_i = self.src(ops[1], 'int'); res_slot = ops[2].reg()
        if coord_i is None or res_slot is None: return None
        res = self.resources.get(res_slot, dict(dim=3, return_type=5))
        dim = res.get('dim', 3); t = 't%d' % res_slot
        off = self._sample_offset(ins)
        ox, oy = (off[0], off[1]) if off else (0, 0)
        # Phase81: D3D ld OOB returns 0; Metal read OOB is
        # undefined/GPU-fault class (0.78 err=145 page faults in
        # simple draws). Clamp coord+mip to the bound texture
        # (placeholder textures included); in-bounds unchanged.
        mip = 'min(uint((%s).w), %s.get_num_mip_levels() - 1u)' % (coord_i, t)
        if dim == 1:  # buffer
            e = '%s.read(min(uint((%s).x), %s.get_width() - 1u))' % (t, coord_i, t)
        elif dim == 2:
            e = ('%s.read(min(uint((%s).x + %d), %s.get_width(%s) - 1u), %s)'
                 % (t, coord_i, ox, t, mip, mip))
        elif dim in (5, 6):
            e = ('%s.read(min(uint3((%s).xyz) + uint3(int3(%d, %d, %d)), '
                 'uint3(%s.get_width(%s) - 1u, %s.get_height(%s) - 1u, '
                 '%s.get_depth(%s) - 1u)), %s)'
                 % (t, coord_i, ox, oy, off[2] if off else 0,
                    t, mip, t, mip, t, mip, mip))
        elif dim == 8:
            # Phase82: texture2d_array<sample> has no
            # get_array_length() on device (1b1e29af/9b549527 PS
            # failed); array index unclamped, as sample() already
            # emits it. Coord xy + mip stay clamped.
            e = ('%s.read(min(uint2((%s).xy) + uint2(int2(%d, %d)), '
                 'uint2(%s.get_width(%s) - 1u, %s.get_height(%s) - 1u)), '
                 'uint((%s).z), %s)'
                 % (t, coord_i, ox, oy, t, mip, t, mip, coord_i, mip))
        elif dim == 9:
            # Phase82: texture2d_ms_array read(coord, array,
            # sample); 2-arg form failed 3 CS on device.
            sample_idx = self.src(ops[3], 'int') if len(ops) > 3 else 'int4(0)'
            if sample_idx is None: return None
            e = ('%s.read(min(uint2((%s).xy) + uint2(int2(%d, %d)), '
                 'uint2(%s.get_width() - 1u, %s.get_height() - 1u)), '
                 'uint((%s).z), '
                 'min(uint((%s).x), %s.get_num_samples() - 1u))'
                 % (t, coord_i, ox, oy, t, t, coord_i, sample_idx, t))
        elif ms or dim == 4:
            sample_idx = self.src(ops[3], 'int') if len(ops) > 3 else 'int4(0)'
            if sample_idx is None: return None
            e = ('%s.read(min(uint2((%s).xy) + uint2(int2(%d, %d)), '
                 'uint2(%s.get_width() - 1u, %s.get_height() - 1u)), '
                 'min(uint((%s).x), %s.get_num_samples() - 1u))'
                 % (t, coord_i, ox, oy, t, t, sample_idx, t))
        else:
            e = ('%s.read(min(uint2((%s).xy) + uint2(int2(%d, %d)), '
                 'uint2(%s.get_width(%s) - 1u, %s.get_height(%s) - 1u)), %s)'
                 % (t, coord_i, ox, oy, t, mip, t, mip, mip))
        if res_slot in self.depth_resources:
            return self._res_swizzle(
                ops[2], 'float4(%s, 0.0f, 0.0f, 1.0f)' % e)
        return self._res_swizzle(ops[2],
                                  self._wrap_tex_result(e, res))

    def resinfo_expr(self, ins):
        ops = ins.operands
        mip = self.src(ops[1], 'int'); res_slot = ops[2].reg()
        if mip is None or res_slot is None: return None
        res = self.resources.get(res_slot, dict(dim=3))
        dim = res.get('dim', 3); t = 't%d' % res_slot
        ret = (ins.token >> 11) & 3   # 0 float, 1 rcp float, 2 uint
        if dim in (4, 9):  # texture2d_ms: no mip argument in MSL
            dims = 'uint4(%s.get_width(), %s.get_height(), 1u, 1u)' % (t, t)
        elif dim == 1:
            dims = 'uint4(%s.get_width(), 1u, 1u, 1u)' % t
        elif dim in (5, 6):
            dims = 'uint4(%s.get_width(uint((%s).x)), %s.get_height(uint((%s).x)), %s.get_depth(uint((%s).x)), %s.get_num_mip_levels())' % (
                t, mip, t, mip, t, mip, t)
        elif dim == 8:
            # Phase82: no get_array_length() on sample-access
            # array textures; report 1 (caveat) instead of
            # failing the whole shader compile.
            self.caveats['resinfo array length reported 1 (no MSL API)'] += 1
            dims = 'uint4(%s.get_width(uint((%s).x)), %s.get_height(uint((%s).x)), 1u, %s.get_num_mip_levels())' % (
                t, mip, t, mip, t)
        elif dim == 2:
            dims = 'uint4(%s.get_width(uint((%s).x)), 1u, 1u, %s.get_num_mip_levels())' % (t, mip, t)
        else:
            dims = 'uint4(%s.get_width(uint((%s).x)), %s.get_height(uint((%s).x)), 1u, %s.get_num_mip_levels())' % (
                t, mip, t, mip, t)
        if ret == 2:
            e = 'as_type<float4>(%s)' % dims
        elif ret == 1:
            e = '(1.0f / float4(%s))' % dims
        else:
            e = 'float4(%s)' % dims
        return self._res_swizzle(ops[2], e)

    # ---- one instruction -> statement(s)
    def translate_insn(self, ins):
        n = ins.name; ops = ins.operands
        sat = ins.saturate
        def S(i, kind='float'):
            return self.src(ops[i], kind) if i < len(ops) else None
        def A(expr):
            if expr is None: return None
            return self.assign(ops[0], expr, sat)
        def need(*exprs):
            return all(e is not None for e in exprs)

        if n.startswith('dcl_') or n == 'customdata':
            return None  # declaration: folded into signature/bindings
        if n in ('hs_decls','hs_control_point_phase','hs_fork_phase',
                 'hs_join_phase','emit','emitthencut','cut','emit_stream',
                 'cut_stream','emitthencut_stream'):
            return self.unsupported_stmt(ins, '(no Metal GS/HS/DS equivalent)')
        if n == 'nop':
            return None
        if n == 'ret':
            return '__RET__'
        if n == 'discard':
            c = S(0, 'int')
            if c is None: return self.unsupported_stmt(ins)
            cond = 'any(%s != 0)' % c if ins.test_nz else 'all(%s == 0)' % c
            return 'if (%s) { discard_fragment(); }' % cond
        if n in ('if', 'breakc', 'continuec', 'retc'):
            c = S(0, 'int')
            if c is None: return self.unsupported_stmt(ins)
            cond = 'any(%s != 0)' % c if ins.test_nz else 'all(%s == 0)' % c
            if n == 'if': return 'if (%s) {' % cond
            if n == 'breakc': return 'if (%s) { break; }' % cond
            if n == 'continuec': return 'if (%s) { continue; }' % cond
            return 'if (%s) { __RET_INNER__ }' % cond
        if n == 'else': return '} else {'
        if n == 'endif': return '}'
        if n == 'loop': return 'for (;;) {'
        if n == 'endloop': return '}'
        if n == 'break': return 'break;'
        if n == 'continue': return 'continue;'
        if n == 'switch':
            c = S(0, 'int')
            if c is None: return self.unsupported_stmt(ins)
            return 'switch ((%s).x) {' % c
        if n == 'case':
            if not ops or not ops[0].immediate:
                return self.unsupported_stmt(ins)
            v = ops[0].immediate[0]
            if v >= 0x80000000: v -= 0x100000000
            return 'case %d:' % v
        if n == 'default': return 'default:'
        if n == 'endswitch': return '}'
        if n == 'sync':
            flags = (ins.token >> 11) & 0xf
            mem = []
            if flags & 2: mem.append('mem_flags::mem_threadgroup')
            if flags & 0xc: mem.append('mem_flags::mem_device')
            if flags & 1 and not mem: mem.append('mem_flags::mem_none')
            return 'threadgroup_barrier(%s);' % ' | '.join(mem or ['mem_flags::mem_threadgroup'])

        # float binary / ternary
        float_bin = {'add':'+','mul':'*','div':'/','min':'min','max':'max'}
        if n in float_bin:
            a, b = S(1), S(2)
            if not need(a, b): return self.unsupported_stmt(ins)
            if n in ('min','max'):
                e = '%s(%s, %s)' % (n, a, b)
            else:
                e = '(%s %s %s)' % (a, float_bin[n], b)
            return A(e) or self.unsupported_stmt(ins)
        if n in ('mad', 'imad', 'umad'):
            kind = 'float' if n == 'mad' else ('int' if n == 'imad' else 'uint')
            a, b, c = S(1, kind), S(2, kind), S(3, kind)
            if not need(a, b, c): return self.unsupported_stmt(ins)
            if n == 'mad':
                e = 'fma(%s, %s, %s)' % (a, b, c)
            else:
                e = 'as_type<float4>((%s * %s) + %s)' % (a, b, c)
            return A(e) or self.unsupported_stmt(ins)
        if n in ('dp2','dp3','dp4'):
            a, b = S(1), S(2)
            if not need(a, b): return self.unsupported_stmt(ins)
            k = n[2]
            e = 'float4(dot((%s).%s, (%s).%s))' % (a, COMP[:int(k)], b, COMP[:int(k)])
            return A(e) or self.unsupported_stmt(ins)
        float_un = {'mov':None,'sqrt':'sqrt','rsq':'rsqrt','rcp':None,
                    'exp':'exp2','log':'log2','frc':'fract',
                    'round_ne':'rint','round_ni':'floor','round_pi':'ceil',
                    'round_z':'trunc','deriv_rtx':'dfdx','deriv_rty':'dfdy',
                    'deriv_rtx_coarse':'dfdx','deriv_rtx_fine':'dfdx',
                    'deriv_rty_coarse':'dfdy','deriv_rty_fine':'dfdy'}
        if n in float_un:
            a = S(1)
            if a is None: return self.unsupported_stmt(ins)
            if 'coarse' in n or 'fine' in n:
                self.caveats['coarse/fine derivative as plain dfdx/dfdy'] += 1
            if n == 'mov': e = a
            elif n == 'rcp': e = '(1.0f / %s)' % a
            else: e = '%s(%s)' % (float_un[n], a)
            return A(e) or self.unsupported_stmt(ins)
        if n == 'sincos':
            a = S(2)
            if a is None: return self.unsupported_stmt(ins)
            stmts = []
            s1 = self.assign(ops[0], 'sin(%s)' % a, sat)
            s2 = self.assign(ops[1], 'cos(%s)' % a, sat)
            if s1 is None or s2 is None: return self.unsupported_stmt(ins)
            return s1 + ' ' + s2
        if n == 'movc':
            c, a, b = S(1, 'int'), S(2), S(3)
            if not need(c, a, b): return self.unsupported_stmt(ins)
            e = 'select(%s, %s, %s != 0)' % (b, a, c)
            return A(e) or self.unsupported_stmt(ins)
        # comparisons -> 0 / 0xffffffff mask
        cmp_ops = {'eq':'==','ne':'!=','ge':'>=','lt':'<'}
        if n in cmp_ops:
            a, b = S(1), S(2)
            if not need(a, b): return self.unsupported_stmt(ins)
            e = 'as_type<float4>(select(int4(0), int4(-1), %s %s %s))' % (
                a, cmp_ops[n], b)
            return A(e) or self.unsupported_stmt(ins)
        icmp = {'ieq':('int','=='),'ine':('int','!='),
                'ige':('int','>='),'ilt':('int','<'),
                'uge':('uint','>='),'ult':('uint','<')}
        if n in icmp:
            kind, op = icmp[n]
            a, b = S(1, kind), S(2, kind)
            if not need(a, b): return self.unsupported_stmt(ins)
            e = 'as_type<float4>(select(int4(0), int4(-1), %s %s %s))' % (a, op, b)
            return A(e) or self.unsupported_stmt(ins)
        if n in ('imul','umul','udiv'):
            kind = 'int' if n == 'imul' else 'uint'
            a, b = S(2, kind), S(3, kind)
            if not need(a, b): return self.unsupported_stmt(ins)
            if n == 'udiv':
                # Phase77: D3D11 udiv by zero = quotient 0xffffffff,
                # remainder = dividend; Metal int div/mod by zero is
                # undefined (rain 16d7116c: counter % u0[2], u0 is an
                # 8B buffer so the count load is OOB->0 in D3D, and
                # the undefined remainder indexed Randoms t0 raw =
                # GPU page fault class, 0.75 err=454 red scene).
                hi = 'as_type<float4>(select(%s %% max(%s, uint4(1u)), %s, %s == uint4(0u)))' % (a, b, a, b)
                lo = 'as_type<float4>(select(%s / max(%s, uint4(1u)), uint4(0xffffffffu), %s == uint4(0u)))' % (a, b, b)
                # DXBC order: destQuotient, destRemainder
                s1 = self.assign(ops[0], lo, sat)
                s2 = self.assign(ops[1], hi, sat)
            else:
                s1 = self.assign(ops[0], 'as_type<float4>(mulhi(%s, %s))' % (a, b), sat)
                s2 = self.assign(ops[1], 'as_type<float4>(%s * %s)' % (a, b), sat)
            if s1 is None or s2 is None: return self.unsupported_stmt(ins)
            return s1 + ' ' + s2
        if n == 'bfi':
            width, off, a, b = S(1,'uint'), S(2,'uint'), S(3,'uint'), S(4,'uint')
            if not need(width, off, a, b): return self.unsupported_stmt(ins)
            # Metal insert_bits offset/bits are scalar uint (DXBC bfi is
            # per-component): emit one call per component. Phase64:
            # 33c6a257/d8291a1a/dbdbf3e9 failed on uint4 offset/bits.
            e = 'as_type<float4>(uint4(%s))' % ', '.join(
                'insert_bits((%s).%s, (%s).%s, (%s).%s, (%s).%s)'
                % (b,c,a,c,off,c,width,c) for c in 'xyzw')
            return A(e) or self.unsupported_stmt(ins)
        # integer / bitwise
        int_bin = {'iadd':('int','+'),'imul':('int','*'),
                   'ishl':('int','<<'),'ishr':('int','>>'),
                   'ushr':('uint','>>'),'udiv':('uint','/'),
                   'umul':('uint','*'),'and':('int','&'),'or':('int','|'),
                   'xor':('int','^')}
        if n in int_bin:
            kind, op = int_bin[n]
            a, b = S(1, kind), S(2, kind)
            if not need(a, b): return self.unsupported_stmt(ins)
            if n in ('ishl','ishr','ushr'):
                b = '(%s & 31)' % b
            e = 'as_type<float4>(%s %s %s)' % (a, op, b)
            return A(e) or self.unsupported_stmt(ins)
        int_fn = {'imax':('int','max'),'imin':('int','min'),
                  'umax':('uint','max'),'umin':('uint','min')}
        if n in int_fn:
            kind, fn = int_fn[n]
            a, b = S(1, kind), S(2, kind)
            if not need(a, b): return self.unsupported_stmt(ins)
            e = 'as_type<float4>(%s(%s, %s))' % (fn, a, b)
            return A(e) or self.unsupported_stmt(ins)
        if n == 'ineg':
            a = S(1, 'int')
            if a is None: return self.unsupported_stmt(ins)
            return A('as_type<float4>(-%s)' % a) or self.unsupported_stmt(ins)
        if n == 'not':
            a = S(1, 'int')
            if a is None: return self.unsupported_stmt(ins)
            return A('as_type<float4>(~%s)' % a) or self.unsupported_stmt(ins)
        # conversions
        if n in ('ftoi','ftou','itof','utof'):
            if n == 'ftoi':
                a = S(1); e = 'as_type<float4>(int4(%s))' % a if a else None
            elif n == 'ftou':
                a = S(1); e = 'as_type<float4>(uint4(%s))' % a if a else None
            elif n == 'itof':
                a = S(1, 'int'); e = 'float4(%s)' % a if a else None
            else:
                a = S(1, 'uint'); e = 'float4(%s)' % a if a else None
            if e is None: return self.unsupported_stmt(ins)
            return A(e) or self.unsupported_stmt(ins)
        if n == 'f16tof32':
            a = S(1, 'uint')
            if a is None: return self.unsupported_stmt(ins)
            parts = ['float(as_type<half>(uint16_t((%s).%s & 0xffffu)))' % (a, c)
                     for c in COMP]
            return A('float4(%s)' % ', '.join(parts)) or self.unsupported_stmt(ins)
        if n == 'f32tof16':
            a = S(1)
            if a is None: return self.unsupported_stmt(ins)
            parts = ['uint(as_type<uint16_t>(half((%s).%s)))' % (a, c) for c in COMP]
            e = 'as_type<float4>(uint4(%s))' % ', '.join(parts)
            return A(e) or self.unsupported_stmt(ins)
        # texture ops
        if n in ('sample','sample_l','sample_b','sample_c','sample_c_lz',
                 'sample_d','gather4','gather4_c','gather4_po',
                 'gather4_po_c'):
            e = self.tex_sample(ins, n)
            if e is None: return self.unsupported_stmt(ins)
            return A(e) or self.unsupported_stmt(ins)
        if n in ('ld','ld_ms'):
            e = self.tex_load(ins, ms=(n == 'ld_ms'))
            if e is None: return self.unsupported_stmt(ins)
            return A(e) or self.unsupported_stmt(ins)
        if n == 'resinfo':
            e = self.resinfo_expr(ins)
            if e is None: return self.unsupported_stmt(ins)
            return A(e) or self.unsupported_stmt(ins)
        if n == 'bufinfo':
            slot = ops[1].reg() if len(ops) > 1 else None
            if slot is None: return self.unsupported_stmt(ins)
            self.caveats['bufinfo: element count from runtime-bound buffer '
                         'length, emitted as u%d_count uniform placeholder' % slot] += 1
            return A('as_type<float4>(uint4(u%d_count, 0u, 0u, 0u))' % slot) \
                or self.unsupported_stmt(ins)
        # structured / raw buffer + UAV (CS subset; also VS structured read)
        if n in ('ld_structured','ld_raw','ld_uav_typed'):
            e = self.buffer_load(ins, n)
            if e is None: return self.unsupported_stmt(ins)
            return A(e) or self.unsupported_stmt(ins)
        if n in ('store_structured','store_raw','store_uav_typed'):
            stmt = self.buffer_store(ins, n)
            return stmt if stmt else self.unsupported_stmt(ins)
        if n.startswith('imm_atomic_'):
            stmt = self.imm_atomic(ins, n)
            return stmt if stmt else self.unsupported_stmt(ins)
        return self.unsupported_stmt(ins)

    def _uint_ptr(self, name, o, const=False):
        # Phase 75: byte-addressed view of a float4* buffer argument.
        # Structured stride is in BYTES and may be 4/8/24 (rain
        # RandomIndex stride 4, 16B buffer): the old float4-unit
        # math max(1,stride//16) addressed element 1 at byte 16 --
        # exactly past the 16B UAV -- and scaled every stride-4
        # index 4x (0.73 first dispatch cs=16d7116c GPU page fault
        # every frame, err to 354, red/black scene). All structured/
        # raw/atomic addressing below is byte-exact now.
        space = 'threadgroup' if o.type == 31 else 'device'
        qual = ' const' if const and o.type == 7 else ''
        return 'reinterpret_cast<%s%s uint*>(%s)' % (space, qual, name)

    def _lens_idx(self, o):
        # Metal buffer index of a structured/raw SRV/UAV, for the
        # ac4_buf_lens[31] guest byte-length array at buffer(15)
        # (phase77; 14/15 are the only indices no CB/SRV/UAV/VB
        # bind uses). TGSM has no lens entry.
        if o.type == 7: return 16 + o.reg()
        if o.type == 30: return 24 + o.reg()
        return None

    def _bound_words(self, o):
        """Guest bound in 4B words as a ulong MSL expression, or
        None when unbounded (SRV slot>14 / UAV slot>6 have no lens
        entry; census max SRV2/UAV3 so every census buffer is
        bounded). TGSM bound is its declared byte size (round10:
        TGSM loads/stores/atomics were completely unchecked)."""
        li = self._lens_idx(o)
        if li is not None and li < 31:
            return 'ulong(ac4_buf_lens[%d] / 4u)' % li
        if o.type == 31:
            info = self.tgsm.get(o.reg(), {})
            return '%dlu' % max(1, (info.get('bytes') or 16) // 4)
        return None

    def _byte_load(self, name, o, byte_expr, mask):
        # Only masked components are read: a .z-only load at the
        # end of a 16B buffer must not read bytes 16..23.
        # Phase77: D3D11 structured/raw OOB load returns 0; a raw
        # Metal pointer OOB page-faults (0.75: err=454, one fault
        # per dispatching frame, red/black scene, err stops in
        # pause when dispatch stops). Clamp per component against
        # the guest byte length the runtime binds at buffer(15).
        # Round10: byte_expr is ulong arithmetic (callers widen
        # before multiply/add): uint idx*stride wrapped past 4GB
        # back into bounds and read the wrong element instead of
        # the D3D OOB zero. TGSM bounded by declared size too.
        ptr = self._uint_ptr(name, o, const=True)
        bound = self._bound_words(o)
        parts = []
        for i in range(4):
            if (mask >> i) & 1:
                if bound is not None:
                    parts.append('(((%s) / 4lu + %dlu) < %s'
                                 ' ? as_type<float>(%s[uint((%s) / 4lu + %dlu)])'
                                 ' : 0.0f)'
                                 % (byte_expr, i, bound, ptr, byte_expr, i))
                else:
                    parts.append('as_type<float>(%s[uint((%s) / 4lu + %dlu)])'
                                 % (ptr, byte_expr, i))
            else:
                parts.append('0.0f')
        return 'float4(%s)' % ', '.join(parts)

    def _byte_store(self, name, o, byte_expr, val, mask):
        # Phase77: D3D11 OOB structured/raw store is dropped;
        # guard each component (see _byte_load, round10 ulong).
        ptr = self._uint_ptr(name, o)
        bound = self._bound_words(o)
        stmts = []
        for i in range(4):
            if not (mask >> i) & 1: continue
            stmt = '%s[uint((%s) / 4lu + %dlu)] = as_type<uint>((%s).%s);' % (
                ptr, byte_expr, i, val, COMP[i])
            if bound is not None:
                stmt = 'if (((%s) / 4lu + %dlu) < %s) %s' % (
                    byte_expr, i, bound, stmt)
            stmts.append(stmt)
        return ' '.join(stmts) if stmts else '(void)(%s);' % val

    def imm_atomic(self, ins, n):
        ops = ins.operands
        # dest, uav/tgsm, coord(index, byte offset), value [, compare]
        # Raw buffers: coord.x is a byte offset. Structured:
        # coord.x = element index, coord.y = byte offset in element.
        name, info = self._buffer_name(ops[1])
        coord = self.src(ops[2], 'int'); val = self.src(ops[3], 'uint')
        if name is None or coord is None or val is None: return None
        stride = info.get('stride', 16) or 16
        self.caveats['imm_atomic on structured/raw buffer via atomic_uint '
                     'reinterpret (stride %dB)' % stride] += 1
        if str(info.get('kind', '')).endswith('raw'):
            idx = '(ulong(uint((%s).x)) / 4lu)' % coord
        else:
            idx = '(ulong(uint((%s).x)) * %dlu + ulong(uint((%s).y)) / 4lu)' % (
                coord, max(1, stride // 4), coord)
        # Round10: phase77 clamped an OOB atomic onto the LAST
        # valid uint -- for a counter UAV that corrupts the real
        # counter (rain byte4 of 8B is the last word). D3D drops
        # OOB atomics; dest is undefined, emit 0. ulong index so
        # idx*stride cannot wrap into bounds. TGSM bounded by
        # declared size (was unchecked).
        bound = self._bound_words(ops[1])
        ptr = '&(reinterpret_cast<device atomic_uint*>(%s)[uint(%s)])' % (name, idx) \
            if ops[1].type != 31 else '&(reinterpret_cast<threadgroup atomic_uint*>(%s)[uint(%s)])' % (name, idx)
        if n == 'imm_atomic_cmp_exch':
            # dest, uav, coord, compare, value (census 0; exact form
            # so a future shader is not silently zeroed).
            if len(ops) < 5: return None
            cmpv = self.src(ops[3], 'uint'); newv = self.src(ops[4], 'uint')
            if cmpv is None or newv is None: return None
            body = ('{ uint ac4_exp = (%s).x; '
                    'atomic_compare_exchange_weak_explicit(%s, &ac4_exp, '
                    '(%s).x, memory_order_relaxed); %s }'
                    % (cmpv, ptr, newv,
                       self.assign(ops[0],
                                   'as_type<float4>(uint4(ac4_exp))',
                                   ins.saturate) or ''))
        else:
            fn = {'imm_atomic_iadd':'atomic_fetch_add_explicit',
                  'imm_atomic_and':'atomic_fetch_and_explicit',
                  'imm_atomic_or':'atomic_fetch_or_explicit',
                  'imm_atomic_xor':'atomic_fetch_xor_explicit',
                  'imm_atomic_exch':'atomic_exchange_explicit',
                  'imm_atomic_imax':'atomic_fetch_max_explicit',
                  'imm_atomic_imin':'atomic_fetch_min_explicit',
                  'imm_atomic_umax':'atomic_fetch_max_explicit',
                  'imm_atomic_umin':'atomic_fetch_min_explicit'}.get(n)
            if fn is None: return None
            if n in ('imm_atomic_imax','imm_atomic_imin'):
                self.caveats['signed imm_atomic max/min emitted as unsigned atomic '
                             '(MSL atomic int variant needs int buffer view)'] += 1
            e = 'as_type<float4>(uint4(%s(%s, (%s).x, memory_order_relaxed)))' % (fn, ptr, val)
            body = self.assign(ops[0], e, ins.saturate)
            if body is None: return None
        if bound is None:
            return body
        zero = self.assign(ops[0], 'float4(0.0f)', ins.saturate)
        if zero is None: return body
        return '%s if (%s < %s) { %s }' % (zero, idx, bound, body)

    def _buffer_name(self, o):
        if o.type == 7: return 't%d_buf' % o.reg(), self.resources.get(o.reg(), {})
        if o.type == 30: return 'u%d_buf' % o.reg(), self.uavs.get(o.reg(), {})
        if o.type == 31: return 'g%d' % o.reg(), self.tgsm.get(o.reg(), {})
        return None, {}

    def buffer_load(self, ins, n):
        ops = ins.operands
        if n == 'ld_uav_typed':
            coord = self.src(ops[1], 'int'); slot = ops[2].reg()
            if coord is None or slot is None: return None
            u = self.uavs.get(slot, dict(dim=3, return_type=5))
            # Phase81: clamp UAV coords (fog dispatch extent
            # 160x92x128 vs 160x96x64 placeholder; D3D drops OOB).
            if u.get('dim') == 1:
                e = 'u%d.read(min(uint((%s).x), u%d.get_width() - 1u))' % (slot, coord, slot)
            elif u.get('dim') in (5, 10):
                e = ('u%d.read(min(uint3((%s).xyz), uint3(u%d.get_width() - 1u, '
                     'u%d.get_height() - 1u, u%d.get_depth() - 1u)))'
                     % (slot, coord, slot, slot, slot))
            elif u.get('dim') == 8:
                e = ('u%d.read(min(uint2((%s).xy), uint2(u%d.get_width() - 1u, '
                     'u%d.get_height() - 1u)), min(uint((%s).z), '
                     'u%d.get_array_length() - 1u))'
                     % (slot, coord, slot, slot, coord, slot))
            else:
                e = ('u%d.read(min(uint2((%s).xy), uint2(u%d.get_width() - 1u, '
                     'u%d.get_height() - 1u)))' % (slot, coord, slot, slot))
            return self._wrap_tex_result(e, u)
        if n == 'ld_raw':
            off = self.src(ops[1], 'int')
            name, info = self._buffer_name(ops[2])
            if off is None or name is None: return None
            self.caveats['raw buffer byte-addressed load'] += 1
            return self._byte_load(name, ops[2],
                                   'ulong(uint((%s).x))' % off,
                                   self.dest_mask(ops[0]))
        # ld_structured dest, index, offset, resource
        idx = self.src(ops[1], 'int'); off = self.src(ops[2], 'int')
        name, info = self._buffer_name(ops[3])
        if idx is None or off is None or name is None: return None
        stride = info.get('stride', 16) or 16
        self.caveats['structured buffer byte-addressed, stride %dB' %
                     stride] += 1
        if stride % 16 == 0 and self.dest_mask(ops[0]) == 0xf and ops[3].type == 31:
            # Exact prior float4 path (guarded shaders unchanged);
            # byte path below only where float4 units were wrong
            # (stride 4/8/24) or a partial mask could over-read.
            _n = max(1, (info.get('bytes') or 16) // 16)
            return ('%s[min(uint((%s).x) * %du + uint((%s).x) / 16u, %du)]'
                    ' /* round10 TGSM clamp */'
                    % (name, idx, stride // 16, off, _n - 1))
        return self._byte_load(
            name, ops[3],
            'ulong(uint((%s).x)) * %dlu + ulong(uint((%s).x))'
            % (idx, stride, off),
            self.dest_mask(ops[0]))

    def buffer_store(self, ins, n):
        ops = ins.operands
        if n == 'store_uav_typed':
            slot = ops[0].reg(); coord = self.src(ops[1], 'int'); val = self.src(ops[2])
            if slot is None or coord is None or val is None: return None
            u = self.uavs.get(slot, dict(dim=3, return_type=5))
            v = val
            if u.get('return_type') == 4: v = 'uint4(as_type<int4>(%s))' % val
            elif u.get('return_type') == 3: v = 'as_type<int4>(%s)' % val
            if u.get('dim') == 1:
                return ('u%d.write(%s, min(uint((%s).x), '
                        'u%d.get_width() - 1u));' % (slot, v, coord, slot))
            if u.get('dim') in (5, 10):
                return ('u%d.write(%s, min(uint3((%s).xyz), '
                        'uint3(u%d.get_width() - 1u, u%d.get_height() - 1u, '
                        'u%d.get_depth() - 1u)));'
                        % (slot, v, coord, slot, slot, slot))
            if u.get('dim') == 8:
                return ('u%d.write(%s, min(uint2((%s).xy), '
                        'uint2(u%d.get_width() - 1u, u%d.get_height() - 1u)), '
                        'min(uint((%s).z), u%d.get_array_length() - 1u));'
                        % (slot, v, coord, slot, slot, coord, slot))
            return ('u%d.write(%s, min(uint2((%s).xy), '
                    'uint2(u%d.get_width() - 1u, u%d.get_height() - 1u)));'
                    % (slot, v, coord, slot, slot))
        if n == 'store_raw':
            name, info = self._buffer_name(ops[0])
            off = self.src(ops[1], 'int'); val = self.src(ops[2])
            if name is None or off is None or val is None: return None
            self.caveats['raw buffer byte-addressed store'] += 1
            return self._byte_store(name, ops[0],
                                    'ulong(uint((%s).x))' % off, val,
                                    ops[0].mask or 0xf)
        # store_structured uav, index, offset, value
        name, info = self._buffer_name(ops[0])
        idx = self.src(ops[1], 'int'); off = self.src(ops[2], 'int')
        val = self.src(ops[3])
        if name is None or idx is None or off is None or val is None: return None
        stride = info.get('stride', 16) or 16
        self.caveats['structured buffer byte-addressed, stride %dB' %
                     stride] += 1
        if stride % 16 == 0 and (ops[0].mask or 0xf) == 0xf and ops[0].type == 31:
            _n = max(1, (info.get('bytes') or 16) // 16)
            return ('if (uint((%s).x) * %du + uint((%s).x) / 16u < %du) '
                    '%s[uint((%s).x) * %du + uint((%s).x) / 16u] = %s;'
                    ' /* round10 TGSM guard */'
                    % (idx, stride // 16, off, _n,
                       name, idx, stride // 16, off, val))
        return self._byte_store(
            name, ops[0],
            'ulong(uint((%s).x)) * %dlu + ulong(uint((%s).x))'
            % (idx, stride, off),
            val, ops[0].mask or 0xf)

    # ---- MSL emission
    def _sig_by_reg(self, sig):
        return {e['register']: e for e in sig if e['register'] < 0xffffff}

    def emit(self):
        sh = self.sh; stage = sh.stage
        in_sig = self._sig_by_reg(sh.inputs)
        out_sig = self._sig_by_reg(sh.outputs)
        in_regs = sorted(set(self.inputs_decl) | set(in_sig))
        out_regs = sorted(set(self.outputs_decl) | set(out_sig))
        used_otypes = set()
        for ins in sh.insns:
            for o in ins.operands: used_otypes.add(o.type)
        lines = []
        # constant buffer structs
        for slot in sorted(self.cbuffers):
            size = max(1, self.cbuffers[slot])
            lines.append('struct Ac4CB%d { float4 v[%d]; };' % (slot, size))
        # stage in/out structs
        def sig_comment(e):
            return ' // %s%d' % (e['name'], e['semantic_index']) if e else ''
        # Phase81 magenta root (0.78 attempt=3 placeholder PS):
        # SV_IsFrontFace/SV_SampleIndex were emitted BOTH as
        # [[front_facing]]/[[sample_id]] params AND as
        # [[user(locnN)]] stage_in varyings no VS writes, so every
        # such pipeline failed creation (locn7/8 mismatch) and the
        # runtime fell back to the magenta placeholder pipeline
        # (433+198 captured PS). SV_VertexID/InstanceID likewise
        # are not vertex attributes. Exclude system inputs from
        # Ac4In; body init below feeds v<reg> from the builtin.
        def is_sys_input(r):
            e = in_sig.get(r)
            if not e: return False
            sysv = e['system_value']; name = e['name'].upper()
            if stage == 'ps' and (sysv in (9, 10) or name in
                    ('SV_ISFRONTFACE', 'SV_SAMPLEINDEX')): return True
            if stage == 'vs' and (sysv in (6, 8) or name in
                    ('SV_VERTEXID', 'SV_INSTANCEID')): return True
            return False
        attr_regs = [r for r in in_regs if not is_sys_input(r)]
        if stage in ('vs', 'ps') and attr_regs:
            lines.append('struct Ac4In {')
            for i, r in enumerate(attr_regs):
                e = in_sig.get(r)
                sysv = e['system_value'] if e else 0
                name = (e['name'].upper() if e else '')
                if stage == 'ps' and (sysv == 1 or name == 'SV_POSITION'):
                    attr = '[[position]]'
                elif stage == 'vs':
                    attr = '[[attribute(%d)]]' % i
                else:
                    interp_attr = {1:'[[flat]]',3:'[[centroid_perspective]]',
                        4:'[[center_no_perspective]]',
                        5:'[[centroid_no_perspective]]',
                        6:'[[sample_no_perspective]]',
                        7:'[[sample_perspective]]'}.get(
                            self.inputs_interp.get(r, 2), '')
                    attr = '[[user(locn%d)]]%s' % (r, interp_attr)
                # Phase 72: integer VS inputs must be declared
                # int4/uint4. As float4, Metal value-converts the
                # packed SINT16/UINT8 layout element (1234 -> 1234.0f)
                # and the body's as_type<int4> then reads the float
                # bit pattern as a huge integer: scene positions
                # stretched ~3x NDC (0/25 verts inside vs 25/25
                # correct, title capture frame_2326 draw 0), the
                # cyan menu background with huge triangles. D3D11
                # delivers SINT/UINT elements sign/zero-extended
                # into the integer shader input; int4/uint4
                # attributes make Metal do exactly that.
                vtype = 'float4'
                if stage == 'vs' and e and e['component_type'] == 1:
                    vtype = 'uint4'
                elif stage == 'vs' and e and e['component_type'] == 2:
                    vtype = 'int4'
                lines.append('    %s v%d %s;%s' % (vtype, r, attr, sig_comment(e)))
            lines.append('};')
        # Phase64: VS with no SV_POSITION output (rain/stream VS:
        # 1b318a78/60526812/dea6309c/e4b109cf/eecff886) is invalid
        # in Metal; add a synthetic [[position]] (0,0,0.5,1).
        vs_no_position = stage == 'vs' and not any(
            (out_sig.get(r) or {}).get('system_value') == 1 or
            ((out_sig.get(r) or {}).get('name') or '').upper() == 'SV_POSITION'
            for r in out_regs)
        if stage in ('vs', 'ps') and (out_regs or vs_no_position or 12 in used_otypes or 15 in used_otypes):
            lines.append('struct Ac4Out {')
            if vs_no_position:
                lines.append('    float4 ac4_pos [[position]]; // synthetic, no SV_POSITION')
            for r in out_regs:
                e = out_sig.get(r)
                sysv = e['system_value'] if e else 0
                name = (e['name'].upper() if e else '')
                if stage == 'vs' and (sysv == 1 or name == 'SV_POSITION'):
                    attr = '[[position]]'
                elif stage == 'ps':
                    attr = '[[color(%d)]]' % r
                else:
                    attr = '[[user(locn%d)]]' % r
                lines.append('    float4 o%d %s;%s' % (r, attr, sig_comment(e)))
            if stage == 'ps' and (12 in used_otypes or 38 in used_otypes or 39 in used_otypes):
                lines.append('    float oDepth [[depth(any)]];')
            if stage == 'ps' and 15 in used_otypes:
                lines.append('    uint oCoverage [[sample_mask]];')
            if stage == 'ps' and 41 in used_otypes:
                lines.append('    uint oStencil [[stencil]];')
            lines.append('};')
        # parameters
        params = []
        if stage in ('vs', 'ps') and attr_regs:
            params.append('Ac4In in [[stage_in]]')
        if stage == 'cs':
            params.append('uint3 ac4_thread_id [[thread_position_in_grid]]')
            params.append('uint3 ac4_thread_group_id [[threadgroup_position_in_grid]]')
            params.append('uint3 ac4_thread_id_in_group [[thread_position_in_threadgroup]]')
            params.append('uint ac4_thread_index_in_group [[thread_index_in_threadgroup]]')
        if stage == 'vs':
            if any((in_sig.get(r) or {}).get('system_value') == 6 for r in in_regs) or 6 in [ (e['system_value']) for e in sh.inputs]:
                params.append('uint ac4_vertex_id [[vertex_id]]')
            if any(e['system_value'] == 8 for e in sh.inputs):
                params.append('uint ac4_instance_id [[instance_id]]')
        if stage == 'ps':
            if any(e['system_value'] == 9 for e in sh.inputs) or 9 in [e['system_value'] for e in sh.inputs]:
                params.append('bool ac4_front_facing [[front_facing]]')
            if any(e['system_value'] == 10 for e in sh.inputs):
                params.append('uint ac4_sample_id [[sample_id]]')
        if 11 in used_otypes:
            params.append('uint ac4_primitive_id [[primitive_id]]')
        if stage == 'ds':
            params.append('float3 vDomain /* DS barycentric; tessellation stub */')
        for slot in sorted(self.cbuffers):
            params.append('constant Ac4CB%d& cb%d [[buffer(%d)]]' % (slot, slot, slot))
        tex_type = {1:'texture_buffer',2:'texture1d',3:'texture2d',
                    4:'texture2d_ms',5:'texture3d',6:'texturecube',
                    7:'texture1d_array',8:'texture2d_array',
                    9:'texture2d_ms_array',10:'texturecube_array'}
        depth_type = {3:'depth2d',6:'depthcube',8:'depth2d_array',
                      10:'depthcube_array',4:'depth2d_ms'}
        scalar = {1:'float',2:'float',3:'int',4:'uint',5:'float',6:'float'}
        for slot in sorted(self.resources):
            res = self.resources[slot]
            if res['kind'] in ('resource_structured','resource_raw'):
                params.append('device const float4* t%d_buf [[buffer(%d)]]'
                              % (slot, 16 + slot))
            elif slot in self.depth_resources:
                params.append('%s<float> t%d [[texture(%d)]]'
                              % (depth_type.get(res['dim'], 'depth2d'), slot, slot))
            else:
                params.append('%s<%s> t%d [[texture(%d)]]%s'
                              % (tex_type.get(res['dim'], 'texture2d'),
                                 scalar.get(res['return_type'], 'float'), slot, slot,
                                 ' /* %d samples */' % res['samples'] if res.get('samples') else ''))
        for slot in sorted(self.samplers):
            params.append('sampler s%d [[sampler(%d)]]%s' % (
                slot, slot, ' /* comparison sampler */' if self.samplers[slot] else ''))
        for slot in sorted(self.uavs):
            u = self.uavs[slot]
            if u['kind'] == 'uav_typed':
                params.append('%s<%s, access::read_write> u%d [[texture(%d)]]'
                              % (tex_type.get(u['dim'], 'texture2d'),
                                 scalar.get(u['return_type'], 'float'), slot, 16 + slot))
            else:
                params.append('device float4* u%d_buf [[buffer(%d)]]'
                              % (slot, 24 + slot))
        if any(ins.name in ('ld_structured','ld_raw','store_structured',
                            'store_raw') or ins.name.startswith('imm_atomic_')
               for ins in sh.insns):
            # Phase77 structured/raw bounds lengths (see _byte_load).
            params.append('constant uint* ac4_buf_lens [[buffer(15)]]')
        if any(ins.name == 'bufinfo' for ins in sh.insns):
            for ins in sh.insns:
                if ins.name == 'bufinfo' and len(ins.operands) > 1:
                    params.append('constant uint& u%d_count [[buffer(30)]]'  # phase64: Metal buffer index max 30 (6b5915ce)
                                  % ins.operands[1].reg())
                    break
        fname = 'ac4_%s_%s' % (stage, sh.fnv)
        if stage == 'vs':
            ret = 'Ac4Out' if (out_regs or vs_no_position) else 'void'
            lines.append('vertex %s %s(%s) {' % (ret, fname, ', '.join(params)))
        elif stage == 'ps':
            ret = 'Ac4Out' if (out_regs or 12 in used_otypes) else 'void'
            lines.append('fragment %s %s(%s) {' % (ret, fname, ', '.join(params)))
        elif stage == 'cs':
            if self.thread_group:
                lines.append('// dcl_thread_group %d, %d, %d (dispatch size; '
                             'Metal takes it from the dispatch call)'
                             % self.thread_group)
            lines.append('kernel void %s(%s) {' % (fname, ', '.join(params)))
        else:
            self.unsupported['stage_' + stage] += 1
            lines.append('// STAGE %s UNSUPPORTED in Metal (no GS/HS/DS); '
                         'body below is a plain-function translation for '
                         'reference/emulation planning only.' % stage.upper())
            lines.append('void %s(%s) {' % (fname, ', '.join(params)))
        body = []
        for slot in sorted(self.tgsm):
            g = self.tgsm[slot]
            # float4 units covering count*stride BYTES (phase75:
            # stride 4/8 was over-allocated 4x/2x, addressing now
            # byte-exact so allocation must match guest bytes).
            n = max(1, (g['count'] * g['stride'] + 15) // 16)
            body.append('threadgroup float4 g%d[%d];' % (slot, n))
        if self.icb:
            vals = ', '.join('float4(%s)' % ', '.join(f32_literal(v) for v in quad)
                             for quad in self.icb)
            body.append('const float4 icb[] = { %s };' % vals)
        for r in range(self.temps):
            body.append('float4 r%d = float4(0.0f);' % r)
        for reg in sorted(self.indexable):
            count, comps = self.indexable[reg]
            body.append('float4 x%d[%d];' % (reg, max(1, count)))
            body.append('for (int i = 0; i < %d; i++) { x%d[i] = float4(0.0f); }'
                        % (max(1, count), reg))
        for r in in_regs:
            if stage in ('vs', 'ps') and is_sys_input(r):
                e = in_sig.get(r); sysv = e['system_value'] if e else 0
                name = (e['name'].upper() if e else '')
                if sysv == 9 or name == 'SV_ISFRONTFACE':
                    body.append('float4 v%d = as_type<float4>(int4('
                        'ac4_front_facing ? -1 : 0)); // SV_IsFrontFace' % r)
                elif sysv == 10 or name == 'SV_SAMPLEINDEX':
                    body.append('float4 v%d = as_type<float4>(uint4('
                        'ac4_sample_id)); // SV_SampleIndex' % r)
                elif sysv == 8 or name == 'SV_INSTANCEID':
                    body.append('float4 v%d = as_type<float4>(uint4('
                        'ac4_instance_id)); // SV_InstanceID' % r)
                else:
                    body.append('float4 v%d = as_type<float4>(uint4('
                        'ac4_vertex_id)); // SV_VertexID' % r)
            elif stage in ('vs', 'ps'):
                e = in_sig.get(r)
                if stage == 'vs' and e and e['component_type'] in (1, 2):
                    body.append('float4 v%d = as_type<float4>(in.v%d);'
                                ' // phase72 integer attribute' % (r, r))
                else:
                    body.append('float4 v%d = in.v%d;' % (r, r))
            else:
                body.append('float4 v%d = float4(0.0f); // stage input (stub)' % r)
        for r in out_regs:
            body.append('float4 o%d = float4(0.0f);' % r)
        if 12 in used_otypes or 38 in used_otypes or 39 in used_otypes:
            body.append('float oDepth = 0.0f;')
        if 15 in used_otypes:
            body.append('uint oCoverage = 0xffffffffu;')
        if 41 in used_otypes:
            body.append('uint oStencil = 0u;')
        if 22 in used_otypes:
            body.append('uint ac4_control_point_id = 0u; // stub')
        if 23 in used_otypes:
            body.append('uint ac4_fork_instance_id = 0u; // stub')
        if 35 in used_otypes and stage == 'ps':
            body.append('uint ac4_coverage = 0xffffffffu; // [[sample_mask]] input TODO')
            self.caveats['input coverage mask as constant all-ones'] += 1

        def return_stmt():
            if stage in ('vs', 'ps') and (out_regs or vs_no_position or 12 in used_otypes or 15 in used_otypes):
                parts = ['Ac4Out out;']
                if vs_no_position:
                    parts.append('out.ac4_pos = float4(0.0f, 0.0f, 0.5f, 1.0f);')
                for r in out_regs:
                    parts.append('out.o%d = o%d;' % (r, r))
                if stage == 'ps' and (12 in used_otypes or 38 in used_otypes or 39 in used_otypes):
                    parts.append('out.oDepth = oDepth;')
                if stage == 'ps' and 15 in used_otypes:
                    parts.append('out.oCoverage = oCoverage;')
                if stage == 'ps' and 41 in used_otypes:
                    parts.append('out.oStencil = oStencil;')
                parts.append('return out;')
                return ' '.join(parts)
            return 'return;'

        indent = 1
        for ins in sh.insns:
            stmt = self.translate_insn(ins)
            if stmt is None:
                continue
            if stmt.startswith('}'):
                indent = max(1, indent - 1)
            stmt = stmt.replace('__RET_INNER__', return_stmt())
            if stmt == '__RET__':
                stmt = return_stmt()
            body.append('    ' * indent + stmt)
            if stmt.endswith('{'):
                indent += 1
        if not body or not body[-1].strip().endswith('return out;') \
                and not body[-1].strip().endswith('return;'):
            body.append('    ' + return_stmt())
        lines.extend(('    ' + b) if not b.startswith('    ') else b for b in body)
        lines.append('}')
        header = [
            '// Generated by dxbc2msl.py from %s (SM%d.%d %s, %d bytes DXBC).'
            % (sh.filename or '?', sh.major, sh.minor, stage, sh.size),
            '// Local/private: derived from game shader data. Not compile-verified',
            '// (no Metal compiler on the build box); pipelines bake on-device.',
            '// unsupported: %d, caveats: %d, decode errors: %d'
            % (sum(self.unsupported.values()), sum(self.caveats.values()),
               len(sh.decode_errors)),
        ]
        for k, v in sorted(self.caveats.items()):
            header.append('// caveat x%d: %s' % (v, k))
        for e in sh.decode_errors:
            header.append('// decode error: %s' % e)
        header.append('// bindings: cb=buffer(slot), t=texture(slot), '
                      's=sampler(slot), u=texture(16+slot)/buffer(24+slot), '
                      'structured t=buffer(16+slot); VS attribute=ISGN order, '
                      'PS user locn=register. Runtime remaps as needed.')
        if sh.rdef.get('bindings'):
            header.append('// RDEF bindings: ' + ', '.join(
                '%s(type%d@%d)' % (b['name'], b['type'], b['bind_point'])
                for b in sh.rdef['bindings'][:24]))
        return '\n'.join(header + ['#include <metal_stdlib>',
                                   'using namespace metal;', ''] + lines) + '\n'

    @property
    def unsupported_total(self):
        return sum(self.unsupported.values())
    @property
    def fully_translated(self):
        return (self.unsupported_total == 0 and not self.sh.decode_errors
                and self.sh.stage in ('vs', 'ps', 'cs'))

def translate_file(path):
    with open(path, 'rb') as f:
        data = f.read()
    sh = parse_dxbc(data, os.path.basename(path))
    tr = Translator(sh)
    msl = tr.emit()
    return sh, tr, msl

# ---------------------------------------------------------------- coverage
def coverage(dirpath, report_path, samples_dir=None):
    files = sorted(f for f in os.listdir(dirpath) if f.endswith('.dxbc'))
    per_stage = collections.defaultdict(lambda: dict(
        total=0, fully=0, fully_clean=0, insns=[], unsupported_insns=0,
        caveat_shaders=0))
    unsupported_ops = collections.Counter()
    caveat_kinds = collections.Counter()
    opcode_hist = collections.Counter()
    decl_hist = collections.Counter()
    decode_error_files = []
    results = {}
    for f in files:
        sh, tr, msl = translate_file(os.path.join(dirpath, f))
        results[f] = (sh, tr, msl)
        st = per_stage[sh.stage]
        st['total'] += 1
        n_ins = sum(1 for i in sh.insns if not i.name.startswith('dcl_')
                    and i.name != 'customdata')
        st['insns'].append(n_ins)
        st['unsupported_insns'] += tr.unsupported_total
        if tr.fully_translated:
            st['fully'] += 1
            if not tr.caveats:
                st['fully_clean'] += 1
        if tr.caveats:
            st['caveat_shaders'] += 1
        unsupported_ops.update(tr.unsupported)
        caveat_kinds.update(tr.caveats)
        for i in sh.insns:
            if i.name.startswith('dcl_') or i.name == 'customdata':
                decl_hist[i.name] += 1
            else:
                opcode_hist[i.name] += 1
        if sh.decode_errors:
            decode_error_files.append((f, sh.decode_errors))
    total = len(files)
    fully = sum(s['fully'] for s in per_stage.values())
    fully_clean = sum(s['fully_clean'] for s in per_stage.values())
    all_insns = [n for s in per_stage.values() for n in s['insns']]
    out = []
    out.append('DXBC -> MSL coverage (dxbc2msl.py)')
    out.append('shaders: %d distinct DXBC in %s' % (total, dirpath))
    out.append('fully translated (zero unsupported, VS/PS/CS): %d (%.1f%%)'
               % (fully, 100.0 * fully / total if total else 0))
    out.append('fully translated with zero caveats: %d (%.1f%%)'
               % (fully_clean, 100.0 * fully_clean / total if total else 0))
    out.append('non-declaration instructions: %d total, %d unsupported (%.2f%%)'
               % (sum(all_insns), sum(unsupported_ops.values()),
                  100.0 * sum(unsupported_ops.values()) / max(1, sum(all_insns))))
    out.append('instructions per shader: min %d, median %d, mean %.1f, max %d'
               % (min(all_insns), statistics.median(all_insns),
                  statistics.mean(all_insns), max(all_insns)))
    out.append('')
    out.append('by stage:')
    for stage in ('vs','ps','cs','gs','hs','ds'):
        s = per_stage.get(stage)
        if not s: continue
        ins = s['insns']
        out.append('  %s: %d shaders, fully %d (%.1f%%), fully-clean %d, '
                   'insns/shader min %d median %d mean %.1f max %d, '
                   'unsupported insns %d, shaders with caveats %d'
                   % (stage, s['total'], s['fully'],
                      100.0 * s['fully'] / s['total'], s['fully_clean'],
                      min(ins), statistics.median(ins), statistics.mean(ins),
                      max(ins), s['unsupported_insns'], s['caveat_shaders']))
    out.append('')
    out.append('top unsupported opcodes (count):')
    for name, c in unsupported_ops.most_common(30):
        out.append('  %-28s %d' % (name, c))
    if not unsupported_ops:
        out.append('  (none)')
    out.append('')
    out.append('caveats (translated but approximate / runtime obligation):')
    for name, c in caveat_kinds.most_common(30):
        out.append('  %6d  %s' % (c, name))
    out.append('')
    out.append('instruction histogram (non-declaration):')
    for name, c in opcode_hist.most_common():
        out.append('  %-28s %d' % (name, c))
    out.append('')
    out.append('declaration histogram:')
    for name, c in decl_hist.most_common():
        out.append('  %-40s %d' % (name, c))
    out.append('')
    out.append('decode errors: %d files' % len(decode_error_files))
    for f, errs in decode_error_files[:20]:
        out.append('  %s: %s' % (f, '; '.join(errs[:3])))
    out.append('')
    out.append('notes: GS/HS/DS never count as fully translated (no Metal '
               'equivalent). MSL is compilable-shaped, not compile-verified '
               '(no Metal compiler on this box).')
    text = '\n'.join(out) + '\n'
    if report_path:
        with open(report_path, 'w') as f:
            f.write(text)
    if samples_dir:
        os.makedirs(samples_dir, exist_ok=True)
        picks = []
        def pick(label, pred, key):
            cand = [(f, v) for f, v in results.items() if pred(v[0], v[1])]
            if cand:
                cand.sort(key=lambda fv: key(fv[1][0], fv[1][1]))
                picks.append((label, cand[0][0]))
        pick('vs_smallest', lambda sh, tr: sh.stage == 'vs', lambda sh, tr: sh.size)
        pick('vs_largest', lambda sh, tr: sh.stage == 'vs', lambda sh, tr: -sh.size)
        pick('ps_smallest', lambda sh, tr: sh.stage == 'ps', lambda sh, tr: sh.size)
        pick('ps_largest', lambda sh, tr: sh.stage == 'ps', lambda sh, tr: -sh.size)
        pick('ps_sample', lambda sh, tr: sh.stage == 'ps' and tr.fully_translated
             and any(i.name == 'sample' for i in sh.insns) and 2000 < sh.size < 6000,
             lambda sh, tr: sh.size)
        pick('cs_smallest', lambda sh, tr: sh.stage == 'cs', lambda sh, tr: sh.size)
        pick('gs_example', lambda sh, tr: sh.stage == 'gs', lambda sh, tr: sh.size)
        for label, f in picks:
            sh, tr, msl = results[f]
            with open(os.path.join(samples_dir, '%s_%s.metal' % (label, f[:-5])), 'w') as fh:
                fh.write(msl)
            out.append('sample %s: %s' % (label, f))
        if report_path:
            with open(report_path, 'w') as f:
                f.write('\n'.join(out) + '\n')
    return text

def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument('path')
    ap.add_argument('-o', '--output')
    ap.add_argument('--coverage')
    ap.add_argument('--samples')
    args = ap.parse_args(argv)
    if os.path.isdir(args.path):
        text = coverage(args.path, args.coverage, args.samples)
        print(text)
        return 0
    sh, tr, msl = translate_file(args.path)
    if args.output:
        with open(args.output, 'w') as f:
            f.write(msl)
        print('%s: stage=%s insns=%d unsupported=%d caveats=%d decode_errors=%d'
              % (args.path, sh.stage, len(sh.insns), tr.unsupported_total,
                 sum(tr.caveats.values()), len(sh.decode_errors)),
              file=sys.stderr)
    else:
        sys.stdout.write(msl)
    return 0

if __name__ == '__main__':
    sys.exit(main())
