#!/usr/bin/python

# Now that we have specific instruction counts, group them.
#
# We put each instruction into a group as we often need to think about
# them as groups (say conditional branches, ALU, LOGICAL, etc).
#
# What would be even better would be metadata indicating functional
# units, latency, etc.  Future work.
#
# I'm adding instructions in here on-demand.  But we really should just
# pour over the ISA spec front-to-back and cover them all.  I just
# haven't had the time and want to focus a bit on extracting useful
# data right now.
#
# Note that vendor extensions show up as illegal instructions from
# the qemu plugin.  cboz shows up as "lq" of all things...  Weird.
#

from abc import ABC, abstractmethod

insn_group_dict = {
                   'prefetch.i' : 'hints',
                   'prefetch.r' : 'hints',
                   'prefetch.w' : 'hints',
                   'pause' : 'hints',

                   'unimp' : 'misc',
                   'ebreak' : 'misc',
                   'sbreak' : 'misc',

                   'ret' : 'ret',
                   'jr' : 'ind_jumps',
                   'jalr' : 'ind_jumps',
                   'j' : 'jumps',
                   'jal' : 'jumps',
                   'call' : 'jumps',
                   'tail' : 'jumps',
                   'jump' : 'jumps',

                   'nop' : 'nops',

                   'lui' : 'alu',
                   'li' : 'alu',
                   'mv' : 'alu',
                   'move' : 'alu',

                   'zext.b' : 'extensions',
                   'c.zext.b' : 'extensions',

                   'and' : 'logical',
                   'andi' : 'logical',

                   'beqz' : 'cbr',
                   'beq' : 'cbr',
                   'blez' : 'cbr',
                   'bgez' : 'cbr',
                   'bge' : 'cbr',
                   'bgeu' : 'cbr',
                   'ble' : 'cbr',
                   'bleu' : 'cbr',
                   'bltz' : 'cbr',
                   'bgtz' : 'cbr',
                   'blt' : 'cbr',
                   'bltu' : 'cbr',
                   'bgt' : 'cbr',
                   'bgtu' : 'cbr',
                   'bnez' : 'cbr',
                   'bne' : 'cbr',

                   'add' : 'alu',
                   'addi' : 'alu',

                   'la' : 'alu',
                   'lla' : 'alu',
                   'la.tls.gd' : 'alu',
                   'la.tls.ie' : 'alu',

                   'neg' : 'alu',

                   'sll' : 'shifts',
                   'slli' : 'shifts',
                   'srl' : 'shifts',
                   'srli' : 'shifts',
                   'sra' : 'shifts',
                   'srai' : 'shifts',
                   'rolw' : 'shifts',
                   'rol' : 'shifts',
                   'ror' : 'shifts',

                   'sub' : 'alu',

                   'lb' : 'loads',
                   'lbu' : 'loads',
                   'lh' : 'loads',
                   'lhu' : 'loads',
                   'lw' : 'loads',

                   'c.lhu' : 'loads',
                   'c.lbu' : 'loads',
                   'c.lh' : 'loads',

                   'not' : 'logical',
                   'or' : 'logical',
                   'ori' : 'logical',
                   'c.not' : 'logical',

                   'auipc' : 'alu',

                   'seqz' : 'conditional',
                   'snez' : 'conditional',
                   'sltz' : 'conditional',
                   'sgtz' : 'conditional',
                   'slti' : 'conditional',
                   'slt' : 'conditional',
                   'sltiu' : 'conditional',
                   'sltu' : 'conditional',
                   'sgt' : 'conditional',
                   'sgtu' : 'conditional',

                   'sb' : 'stores',
                   'sh' : 'stores',
                   'sw' : 'stores',
                   'c.sb' : 'stores',
                   'c.sh' : 'stores',

                   'fence' : 'atomics',
                   'fence.i' : 'atomics',
                   'fence.tso' : 'atomics',

                   'rdcycle' : 'misc',
                   'rdinstret' : 'misc',
                   'rdtime' : 'misc',
                   'rdcycleh' : 'misc',
                   'rdinstreth' : 'misc',
                   'rdtimeh' : 'misc',
                   'ecall' : 'misc',
                   'scall' : 'misc',

                   'xor' : 'logical',
                   'xori' : 'logical',

                   'lwu' : 'loads',
                   'ld' : 'loads',
                   'sd' : 'stores',

                   'sext.w' : 'extensions',
                   'addw' : 'alu',
                   'addw' : 'alu',
                   'addiw' : 'alu',
                   'negw' : 'alu',

                   'sllw' : 'shifts',
                   'slliw' : 'shifts',
                   'srlw' : 'shifts',
                   'srliw' : 'shifts',
                   'sraiw' : 'shifts',

                   'subw' : 'alu',

                   'lr.w' : 'atomics',
                   'sc.w' : 'atomics',
                   'amoadd.w' : 'atomics',
                   'amoswap.w' : 'atomics',
                   'amoand.w' : 'atomics',
                   'amoor.w' : 'atomics',
                   'amoxor.w' : 'atomics',
                   'amomax.w' : 'atomics',
                   'amomaxu.w' : 'atomics',
                   'amomin.w' : 'atomics',
                   'amominu.w' : 'atomics',
                   'lr.w.aq' : 'atomics',
                   'sc.w.aq' : 'atomics',
                   'amoadd.w.aq' : 'atomics',
                   'amoswap.w.aq' : 'atomics',
                   'amoand.w.aq' : 'atomics',
                   'amoor.w.aq' : 'atomics',
                   'amoxor.w.aq' : 'atomics',
                   'amomax.w.aq' : 'atomics',
                   'amomaxu.w.aq' : 'atomics',
                   'amomin.w.aq' : 'atomics',
                   'amominu.w.aq' : 'atomics',
                   'lr.w.rl' : 'atomics',
                   'sc.w.rl' : 'atomics',
                   'amoadd.w.rl' : 'atomics',
                   'amoswap.w.rl' : 'atomics',
                   'amoand.w.rl' : 'atomics',
                   'amoor.w.rl' : 'atomics',
                   'amoxor.w.rl' : 'atomics',
                   'amomax.w.rl' : 'atomics',
                   'amomaxu.w.rl' : 'atomics',
                   'amomin.w.rl' : 'atomics',
                   'amominu.w.rl' : 'atomics',
                   'lr.w.aq.rl' : 'atomics',
                   'sc.w.aq.rl' : 'atomics',
                   'amoadd.w.aq.rl' : 'atomics',
                   'amoswap.w.aq.rl' : 'atomics',
                   'amoand.w.aq.rl' : 'atomics',
                   'amoor.w.aq.rl' : 'atomics',
                   'amoxor.w.aq.rl' : 'atomics',
                   'amomax.w.aq.rl' : 'atomics',
                   'amomaxu.w.aq.rl' : 'atomics',
                   'amomin.w.aq.rl' : 'atomics',
                   'amominu.w.aq.rl' : 'atomics',
                   'lr.d' : 'atomics',
                   'sc.d' : 'atomics',
                   'amoadd.d' : 'atomics',
                   'amoswap.d' : 'atomics',
                   'amoand.d' : 'atomics',
                   'amoor.d' : 'atomics',
                   'amoxor.d' : 'atomics',
                   'amomax.d' : 'atomics',
                   'amomaxu.d' : 'atomics',
                   'amomin.d' : 'atomics',
                   'amominu.d' : 'atomics',
                   'lr.d.aq' : 'atomics',
                   'sc.d.aq' : 'atomics',
                   'amoadd.d.aq' : 'atomics',
                   'amoswap.d.aq' : 'atomics',
                   'amoand.d.aq' : 'atomics',
                   'amoor.d.aq' : 'atomics',
                   'amoxor.d.aq' : 'atomics',
                   'amomax.d.aq' : 'atomics',
                   'amomaxu.d.aq' : 'atomics',
                   'amomin.d.aq' : 'atomics',
                   'amominu.d.aq' : 'atomics',
                   'lr.d.rl' : 'atomics',
                   'sc.d.rl' : 'atomics',
                   'amoadd.d.rl' : 'atomics',
                   'amoswap.d.rl' : 'atomics',
                   'amoand.d.rl' : 'atomics',
                   'amoor.d.rl' : 'atomics',
                   'amoxor.d.rl' : 'atomics',
                   'amomax.d.rl' : 'atomics',
                   'amomaxu.d.rl' : 'atomics',
                   'amomin.d.rl' : 'atomics',
                   'amominu.d.rl' : 'atomics',
                   'lr.d.aq.rl' : 'atomics',
                   'sc.d.aq.rl' : 'atomics',
                   'amoadd.d.aq.rl' : 'atomics',
                   'amoswap.d.aq.rl' : 'atomics',
                   'amoand.d.aq.rl' : 'atomics',
                   'amoor.d.aq.rl' : 'atomics',
                   'amoxor.d.aq.rl' : 'atomics',
                   'amomax.d.aq.rl' : 'atomics',
                   'amomaxu.d.aq.rl' : 'atomics',
                   'amomin.d.aq.rl' : 'atomics',
                   'amominu.d.aq.rl' : 'atomics',

                   'c.mul' : 'multiply',
                   'mul' : 'multiply',
                   'mulh' : 'multiply',
                   'mulhu' : 'multiply',
                   'mulhsu' : 'multiply',
                   'div' : 'div_rem',
                   'divu' : 'div_rem',
                   'rem' : 'div_rem',
                   'remu' : 'div_rem',
                   'mulw' : 'multiply',
                   'divw' : 'div_rem',
                   'divuw' : 'div_rem',
                   'remw' : 'div_rem',
                   'remuw' : 'div_rem',

                   'flh' : 'FP load',
                   'fsh' : 'FP store',
                   'fmv.x.h' : 'FP move/convert',
                   'fmv.h.x' : 'FP move/convert',
                   'fmv.h' : 'FP move/convert',
                   'fneg.h' : 'FP ALU',
                   'fabs.h' : 'FP ALU',
                   'fsgnj.h' : 'FP ALU',
                   'fsgnjn.h' : 'FP ALU',
                   'fsgnjx.h' : 'FP ALU',
                   'fadd.h' : 'FP ALU',
                   'fsub.h' : 'FP ALU',
                   'fmul.h' : 'FP ALU',
                   'fdiv.h' : 'FP ALU',
                   'fsqrt.h' : 'FP ALU',
                   'fmin.h' : 'FP ALU',
                   'fmax.h' : 'FP ALU',
                   'fmadd.h' : 'FP ALU',
                   'fnmadd.h' : 'FP ALU',
                   'fnmadd.s' : 'FP ALU',
                   'fnmsub.d' : 'FP ALU',
                   'fnmadd.d' : 'FP ALU',
                   'fmsub.h' : 'FP ALU',
                   'fmsub.s' : 'FP ALU',
                   'fnmsub.h' : 'FP ALU',
                   'fnmsub.s' : 'FP ALU',
                   'fcvt.w.h' : 'FP ALU',
                   'fcvt.s.w' : 'FP ALU',
                   'fcvt.s.l' : 'FP ALU',
                   'fcvt.wu.h' : 'FP ALU',
                   'st' : 'stores',
                   'sext.b' : 'extensions',
                   'sext.h' : 'extensions',
                   'zext.h' : 'extensions',
                   'c.zext.h' : 'extensions',
                   'c.zext.w' : 'extensions',
                   'c.sext.b' : 'extensions',
                   'c.sext.h' : 'extensions',

                   'add.uw' : 'alu',
                   'andn' : 'logical',
                   'xnor' : 'logical',
                   'orn' : 'logical',
                   'rori' : 'shifts',
                   'slli.uw' : 'shifts',
                   'sraiw' : 'shifts',
                   'sraw' : 'shifts',
                   'slliw' : 'shifts',
                   'bset' : 'bitmanip',
                   'bext' : 'bitmanip',
                   'bexti' : 'bitmanip',
                   'bseti' : 'bitmanip',
                   'binv' : 'bitmanip',
                   'binvi' : 'bitmanip',
                   'bclri' : 'bitmanip',
                   'bclr' : 'bitmanip',
                   'max' : 'minmax',
                   'min' : 'minmax',
                   'minu' : 'minmax',
                   'maxu' : 'minmax',
                   'flt.s' : 'FP conditional',
                   'flt.d' : 'FP conditional',
                   'fle.s' : 'FP conditional',
                   'fle.d' : 'FP conditional',
                   'feq.s' : 'FP conditional',
                   'feq.d' : 'FP conditional',
                   'fleq.s' : 'FP conditional',
                   'fleq.d' : 'FP conditional',
                   'flt' : 'FP conditional',
                   'fsd' : 'FP store',
                   'fld' : 'FP load',
                   'fsw' : 'FP store',
                   'flw' : 'FP load',
                   'fmul' : 'FP multiply',
                   'fmul.s' : 'FP multiply',
                   'fmul.d' : 'FP multiply',
                   'fadd' : 'FP ALU',
                   'fli.s' : 'FP ALU',
                   'fli.d' : 'FP ALU',
                   'fround.s' : 'FP ALU',
                   'fround.d' : 'FP ALU',
                   'fadd.s' : 'FP ALU',
                   'fadd.d' : 'FP ALU',
                   'fsub.s' : 'FP ALU',
                   'fsub.d' : 'FP ALU',
                   'fneg.s' : 'FP ALU',
                   'fneg.d' : 'FP ALU',
                   'fabs.d' : 'FP ALU',
                   'fabs.s' : 'FP ALU',
                   'fmin.s' : 'FP ALU',
                   'fmin.d' : 'FP ALU',
                   'fmax.s' : 'FP ALU',
                   'fmax.d' : 'FP ALU',
                   'fmadd.s' : 'FP ALU',
                   'fmadd.d' : 'FP ALU',
                   'fmsub.d' : 'FP ALU',
                   'fclass.d' : 'FP ALU',
                   'fdiv.s' : 'FP DIV/SQRT',
                   'fdiv.d' : 'FP DIV/SQRT',
                   'sh1add' : 'shadd',
                   'sh2add' : 'shadd',
                   'sh3add' : 'shadd',
                   'sh1add.uw' : 'shadd',
                   'sh2add.uw' : 'shadd',
                   'sh3add.uw' : 'shadd',
                   'fmv.s.x' : 'FP move/convert',
                   'illegal' : 'illegal/special',
                   'fmv.s.w' : 'FP move/convert',
                   'fcvt.d.l' : 'FP move/convert',
                   'fcvt.d.s' : 'FP move/convert',
                   'fmv.x.d' : 'FP move/convert',
                   'fcvt.w.d' : 'FP move/convert',
                   'fmv.s' : 'FP move/convert',
                   'fcvt.w.s' : 'FP move/convert',
                   'fcvt.d.lu' : 'FP move/convert',
                   'fcvt.d.w' : 'FP move/convert',
                   'fcvt.lu.d' : 'FP move/convert',
                   'fcvt.l.d' : 'FP move/convert',
                   'fcvt.l.s' : 'FP move/convert',
                   'fcvt.s.d' : 'FP move/convert',
                   'fcvt.d.wu' : 'FP move/convert',
                   'fcvt.wu.d' : 'FP move/convert',
                   'fcvt.s.lu' : 'FP move/convert',
                   'fcvt.lu.s' : 'FP move/convert',
                   'fcvt.s.d' : 'FP move/convert',
                   'fcvt.wu.s' : 'FP move/convert',
                   'fmv.d' : 'FP move/convert',
                   'fmv.d.x' : 'FP move/convert',
                   'fmv.x.s' : 'FP move/convert',
                   'fcvt.s.wu' : 'FP move/convert',
                   'frrm' : 'FP special',
                   'fsrm' : 'FP special',
                   'frflags' : 'FP special',
                   'fsflags' : 'FP special',
                   'fsgnj.d' : 'FP ALU',
                   'fsgnj.s' : 'FP ALU',
                   'ctz' : 'bitmanip',
                   'clz' : 'bitmanip',
                   'clzw' : 'bitmanip',
                   'cpop' : 'bitmanip',
                   'orc.b' : 'bitmanip',
                   'rev8' : 'bitmanip',
                   'roriw' : 'shifts',
                   'fsqrt.d' : 'FP ALU',
                   'fsqrt.s' : 'FP ALU',
                   'lq' : 'lq',
                   'csrrs' : 'csr',
                   'csrrwi' : 'csr',
                   'vmv1r.v' : 'vector',
                   'vmor.mm' : 'vector',
                   'vse64.v' : 'vstore',
                   'vse32.v' : 'vstore',
                   'vmv.v.i' : 'vector',
                   'vmv.v.x' : 'vector',
                   'vmv.s.x' : 'vector',
                   'vmv.x.s' : 'vector',
                   'vmorn.mm' : 'vector',
                   'vwsll.vi' : 'vector',
                   'vmulhu.vx' : 'vector',
                   'vror.vi' : 'vector',
                   'vwsll.vx' : 'vector',

                   'vsetvli' : 'vsetvl',
                   'vsetivli' : 'vsetvl',
                   'vid.v' : 'vector',
                   'vle64.v' : 'vload',
                   'vle32.v' : 'vload',
                   'vle16ff.v' : 'vload',
                   'vle16.v' : 'vload',
                   'vand.vx' : 'vector',
                   'vand.vi' : 'vector',
                   'vand.vv' : 'vector',
                   'vandn.vv' : 'vector',

                   'vxor.vv' : 'vector',
                   'vxor.vi' : 'vector',
                   'vor.vv' : 'vector',
                   'vor.vx' : 'vector',
                   'vnsra.vi' : 'vector',
                   'vnsra.wx' : 'vector',
                   'vnsra.vx' : 'vector',
                   'vnsra.wi' : 'vector',
                   'vaaddu.vv' : 'vector',
                   'vnmsub.vv' : 'vector',
                   'vmadd.vv' : 'vector',
                   'vadd.vi' : 'vector',
                   'vadd.vv' : 'vector',
                   'vadd.vx' : 'vector',
                   'vsub.vx' : 'vector',
                   'vmul.vx' : 'vector',
                   'vwmacc.vv' : 'vector',
                   'vwmul.vx' : 'vector',
                   'vwmul.vv' : 'vector',
  				   'vmulh.vv' : 'vector',
                   'vmulh.vx' : 'vector',
                   'vnmsac.vx' : 'vector',
                   'vnmsub.vx' : 'vector',
                   'vrsub.vx' : 'vector',
                   'vrsub.vi' : 'vector',
                   'vsrl.vv' : 'vector',
                   'vsrl.vx' : 'vector',
                   'vsrl.vi' : 'vector',
                   'vsra.vi' : 'vector',
                   'vsse8.v' : 'vstore',
                   'vsse16.v' : 'vstore',
                   'vsse32.v' : 'vstore',
                   'vsse64.v' : 'vstore',
                   'vmnand.mm' : 'vector',
                   'vmand.mm' : 'vector',
                   'vluxei64.v' : 'vload',
                   'vluxei8.v' : 'vload',
                   'vmsne.vi' : 'vector',
                   'vmsne.vv' : 'vector',
                   'vmsltu.vx' : 'vector',
                   'vmslt.vx' : 'vector',
                   'vmsne.vx' : 'vector',
                   'vmseq.vv' : 'vector',
                   'vmseq.vi' : 'vector',
                   'vmseq.vx' : 'vector',
                   'vmsgt.vi' : 'vector',
                   'vmerge.vvm' : 'vector',
                   'vmerge.vim' : 'vector',
                   'vmerge.vxm' : 'vector',
                   'vse8.v' : 'vstore',
                   'vse16.v' : 'vstore',
                   'vs1r.v' : 'vstore',
                   'vl1re64.v' : 'vload',
                   'vle8.v' : 'vload',
                   'vle8ff.v' : 'vload',
                   'vzext.vf4' : 'vector',
                   'vzext.vf2' : 'vector',
                   'vsext.vf2' : 'vector',
                   'vsext.vf4' : 'vector',
                   'vsll.vi' : 'vector',
                   'vsll.vv' : 'vector',
                   'vsll.vx' : 'vector',
                   'vluxei16.v' : 'vload',
                   'vwredsum.vs' : 'vector',
                   'vredsum.vs' : 'vector',
                   'vredmax.vs' : 'vector',
                   'vrgather.vv' : 'vector',
                   'vrgatherei16.vv' : 'vector',
                   'vnsrl.wx' : 'vector',
                   'vredor.vs' : 'vector',
                   'vfredosum.vs' : 'vector',
                   'vfredusum.vs' : 'vector',
                   'vfredmax.vs' : 'vector',
                   'vmv2r.v' : 'vector',
                   'vmin.vv' : 'vector',
                   'vminu.vv' : 'vector',
                   'vmax.vv' : 'vector',
                   'vmin.vx' : 'vector',
                   'vmax.vx' : 'vector',
                   'vluxei32.v' : 'vload',
                   'vcpop.m' : 'vector',
                   'vlse64.v' : 'vload',
                   'vlse32.v' : 'vload',
                   'vlse16.v' : 'vload',
                   'vlse8.v' : 'vload',
                   'vl1re32.v' : 'vload',
                   'vsuxei64.v' : 'vstore',
                   'vsuxei16.v' : 'vstore',
                   'vsuxei32.v' : 'vstore',
                   'vmsif.m' : 'vector',
                   'vmsleu.vi' : 'vector',
                   'vmsleu.vv' : 'vector',
                   'vmsle.vi' : 'vector',
                   'vmsleu.vx' : 'vector',
                   'vmsle.vx' : 'vector',
                   'vmsle.vv' : 'vector',
                   'vmsgt.vx' : 'vector',
                   'vmsgtu.vi' : 'vector',
                   'vmsgtu.vx' : 'vector',
                   'vwaddu.vx' : 'vector',
                   'vredxor.vs' : 'vector',
                   'vzext.vf8' : 'vector',
                   'vmadd.vx' : 'vector',
                   'vsub.vv' : 'vector',
                   'vsub.vx' : 'vector',
                   'vmacc.vx' : 'vector',
                   'vmacc.vv' : 'vector',
                   'vwadd.vv' : 'vector',
                   'vwadd.vx' : 'vector',
                   'vwadd.wv' : 'vector',
                   'vwsub.vv' : 'vector',
                   'vwsub.wv' : 'vector',
                   'vwaddu.vv' : 'vector',
                   'vwsubu.vv' : 'vector',
                   'vwaddu.wv' : 'vector',
                   'vwmulu.vx' : 'vector',
                   'vdiv.vv' : 'vector',
                   'vdivu.vv' : 'vector',
                   'vwmulu.vv' : 'vector',
                   'vsra.vx' : 'vector',
                   'vmul.vv' : 'vector',
                   'vsra.vv' : 'vector',
                   'vfirst.m' : 'vector',
                   'vfmv.f.s' : 'vector',
                   'vfwcvt.f.x.v' : 'vector',
                   'vfmv.s.f' : 'vector',
                   'vcompress.vm' : 'vector',
                   'vslidedown.vx' : 'vector',
                   'vfmv.v.f' : 'vector',

                   'vsm.v' : 'vstore',
                   'vlm.v' : 'vload',
                   'vredmin.vs' : 'vector',
                   'vfcvt.rtz.x.f.v' : 'vector',
                   'vfrsub.vf' : 'vector',

                   'vl1re8.v' : 'vload',
                   'vl2re8.v' : 'vload',
                   'vslidedown.vi' : 'vector',
                   'vmv.v.v' : 'vector',
                   'vredand.vs' : 'vector',
                   'vslideup.vi' : 'vector',
                   'vs2r.v' : 'vstore',
                   'vsoxei64.v' : 'vstore',
                   'cpopw' : 'bitmanip',
                   'vmsltu.vv' : 'vector',
                   'vmandn.mm' : 'vector',
                   'vnsrl.wi' : 'vector',
                   'vs8r.v' : 'vstore',
                   'vl8re8.v' : 'vload',
                   'vsaddu.vx' : 'vector',
                   'vl1re16.v' : 'vload',
                   'vslideup.vx' : 'vector',
                   'vmslt.vv' : 'vector',
                   'vxor.vx' : 'vector',
                   'vmxor.mm' : 'vector',
                   'vwsubu.wv' : 'vector',
                   'vl4re8.v' : 'vload',
                   'vs4r.v' : 'vstore',
                   'vrgather.vi' : 'vector',
                   'vwmulsu.vv' : 'vector',
                   'vwmaccu.vv' : 'vector',
                   'vmv8r.v' : 'vector',
                   'vwredsumu.vs' : 'vector',
                   'vfadd.vv' : 'vector',
                   'vfsub.vv' : 'vector',
                   'vfmadd.vv' : 'vector',
                   'vfmul.vv' : 'vector',
                   'vmfle.vv' : 'vector',
                   'vmflt.vv' : 'vector',
                   'vfsgnjn.vv' : 'vector',
                   'vfmacc.vv' : 'vector',
                   'vslide1down.vx' : 'vector',
                   'vfslide1up.vf' : 'vector',
                   'vsext.vf8' : 'vector',
                   'vl2re64.v' : 'vload',
                   'vl2re32.v' : 'vload',
                   'vslide1up.vx' : 'vector',
                   'vfslide1down.vf' : 'vector',
                   'vfwcvt.f.f.v' : 'vector',
                   'vfdiv.vv' : 'vector',
                   'vfmul.vf' : 'vector',
                   'vfmsub.vv' : 'vector',
                   'vfnmsub.vv' : 'vector',
                   'vfnmsac.vv' : 'vector',
                   'vfmsac.vv' : 'vector',
                   'vfsqrt.v' : 'vector',
                   'vfsgnjx.vv' : 'vector',
                   'vfmax.vv' : 'vector',

                   'vt.maskc' : 'alu-cond',
                   'vt.maskcn' : 'alu-cond',
                   'czero.nez' : 'alu-cond',
                   'czero.eqz' : 'alu-cond',
                   'amoswap.d.aqrl' : 'atomic',
                   'lr.d.aqrl' : 'atomic',
                   'amoadd.w.aqrl' : 'atomic',
                   'sc.d.aqrl' : 'atomic',
                   'mop.r.3' : 'vector',
                   'vrol.vv' : 'vector',
                   'vror.vv' : 'vector',
}

class RISCVInsn():
    def __init__(self, opcode, rd=None, rs1=None, rs2=None, imm=None):
        self.opcode = opcode
        self.rd = rd
        self.rs1 = rs1
        self.rs2 = rs2
        self.imm = imm

    def __str__(self):
        return f"opcode {self.opcode} rd {self.rd} rs2 {self.rs2} rs1 {self.rs1} imm {self.imm}"


def insn_is_store(opcode):
    if opcode in ['sb', 'sh', 'sw', 'sd']:
        return True

    return False

def insn_is_load(opcode):
    if opcode in ['lb', 'lh', 'lw', 'ld']:
        return True

    return False


'''
For stores we expect:
"sd                      zero,24(sp)"

collect_line[0] = opcode
collect_line[1] = rs2,imm(rs1)
'''
def parse_store(collect_line: list[str]) -> RISCVInsn:
    opcode = collect_line[0]

    operands = collect_line[1].split(',')
    rs2 = operands[0]

    imm_rs1 = operands[1].split('(')
    imm = imm_rs1[0]
    if imm == 'zero':
        imm = 0
    else:
        imm = int(imm)

    rs1 = imm_rs1[1][:-1]

    return RISCVInsn(opcode, rs1=rs1, rs2=rs2, imm=imm)


'''
For loads we expect:
"ld                      a3,16(s0)"

collect_line[0] = opcode
collect_line[1] = rd,imm(rs1)
'''
def parse_load(collect_line: list[str]) -> RISCVInsn:
    opcode = collect_line[0]

    operands = collect_line[1].split(',')
    rd = operands[0]

    imm_rs1 = operands[1].split('(')
    imm = imm_rs1[0]
    if imm == 'zero':
        imm = 0
    else:
        imm = int(imm)

    rs1 = imm_rs1[1][:-1]

    return RISCVInsn(opcode, rs1=rs1, rd=rd, imm=imm)


def parse_fusable_insn(collect_line: list[str]) -> RISCVInsn:
    opcode = collect_line[0]

    if insn_is_store(opcode):
        return parse_store(collect_line)

    if insn_is_load(opcode):
        return parse_load(collect_line)

    operands = collect_line[1].split(',')

    match opcode:
        # auipc rd, imm
        # lui rd, imm
        case 'auipc'| 'lui':
            rd = operands[0]
            imm = operands[1]
            return RISCVInsn(opcode, rd=rd, imm=imm)
        # addi/addiw rd, rs1, imm
        case 'addi' | 'addiw':
            rd = operands[0]
            rs1 = operands[1]
            imm = operands[2]
            return RISCVInsn(opcode, rd=rd, rs1=rs1, imm=imm)
        # add/add.uw rd, rs1, rs2
        case 'add' | 'addw' |'add.uw' | 'sub' | 'subw' | \
            'xor' | 'xnor' | 'and' | 'andn' | 'or' | 'orn' | 'max':
            rd = operands[0]
            rs1 = operands[1]
            rs2 = operands[2]
            return RISCVInsn(opcode, rd=rd, rs1=rs1, rs2=rs2)
        # slli/srli rd, rs1, imm
        case 'slli' | 'srli' | 'andi':
            rd = operands[0]
            rs1 = operands[1]
            imm = operands[2]
            return RISCVInsn(opcode, rd=rd, rs1=rs1, imm=imm)
        case 'sh1add' | 'sh2add' |'sh3add' | 'sh1add.uw' | 'sh2add.uw' |'sh3add.uw':
            rd = operands[0]
            rs1 = operands[1]
            rs2 = operands[2]
            return RISCVInsn(opcode, rd=rd, rs1=rs1, rs2=rs2)
        case 'orc.b' | 'not' | 'ctz' | 'neg':
            rd = operands[0]
            rs1 = operands[1]
            return RISCVInsn(opcode, rd=rd, rs1=rs1)
    return None


class RISCVInsnsMacroFusion(ABC):
    def __init__(self, name, opcode1, opcode2):
        self.name = name
        self.opcode1 = opcode1
        self.opcode2 = opcode2

    @abstractmethod
    def check_if_macrofusion_possible(self,
                                      insn1: RISCVInsn,
                                      insn2: RISCVInsn) -> bool:
        if insn1.opcode != self.opcode1 or insn2.opcode != self.opcode2:
            return False

        return True


class StorePairMacroFusion(RISCVInsnsMacroFusion):
    def check_if_macrofusion_possible(self, insn1, insn2):
        if not super().check_if_macrofusion_possible(insn1, insn2):
            return False

        if insn1.imm == insn2.imm:
            return False

        store_size = 0
        match insn1.opcode:
            case 'sb':
                store_size = 1
            case 'sh':
                store_size = 2
            case 'sw':
                store_size = 4
            case 'sd':
                store_size = 8

        if (insn1.imm % store_size == 0
            and insn2.imm % store_size == 0
            and abs(insn1.imm - insn2.imm) == store_size
        ):
            return True

        return False

'''
This class tries to model a basic fusion case where,
for insn1 and insn2:

insn1: opcode1 rd  rs1   rs2(or imm)
insn2: opcode2 rd  rs1   rs2(or imm)

A fusion with opcode1 + opcode2 happens if

insn1.rd = insn2.rs1

Note that we're NOT put restrictions on insn2.rd.
'''
class SimpleMacroFusion(RISCVInsnsMacroFusion):
    def check_if_macrofusion_possible(self, insn1, insn2):
        if not super().check_if_macrofusion_possible(insn1, insn2):
            return False

        if insn1.rd != insn2.rs1:
            return False

        return True

'''
Model this fusion:

addiw rd, rs1, imm
lw rd, 0(rs1)
'''
class ADDIWLWMacroFusion(SimpleMacroFusion):
    def __init__(self):
        super().__init__("addiw+lw", "addiw", "lw")

    def check_if_macrofusion_possible(self, insn1, insn2):
        if not super().check_if_macrofusion_possible(insn1, insn2):
            return False

        if int(insn2.imm) == 0:
            return True

        return False


'''
Model fusions with slli4 (immediate 4):

slli rd, rs1, 4
opcode2 ...
'''
class SLLI4MacroFusion(SimpleMacroFusion):
    def __init__(self, opcode2):
        name = "slli4+" + opcode2
        super().__init__(name, "slli", opcode2)

    def check_if_macrofusion_possible(self, insn1, insn2):
        if not super().check_if_macrofusion_possible(insn1, insn2):
            return False

        if int(insn1.imm) == 4:
            return True

        return False


'''
Model fusions with slli14 (immediate 1-4):

slli rd, rs1, 1-4
opcode2 ...
'''
class SLLI14MacroFusion(SimpleMacroFusion):
    def __init__(self, opcode2):
        name = "slli14+" + opcode2
        super().__init__(name, "slli", opcode2)

    def check_if_macrofusion_possible(self, insn1, insn2):
        if not super().check_if_macrofusion_possible(insn1, insn2):
            return False

        if 1 <= int(insn1.imm) <= 4:
            return True

        return False


'''
Model fusions with slli14 (immediate 1-4):

slli rd, rs1, 1-4
opcode2 ...
'''
class SLLI14MacroFusion(SimpleMacroFusion):
    def __init__(self, opcode2):
        name = "slli14+" + opcode2
        super().__init__(name, "slli", opcode2)

    def check_if_macrofusion_possible(self, insn1, insn2):
        if not super().check_if_macrofusion_possible(insn1, insn2):
            return False

        if 1 <= int(insn1.imm) <= 4:
            return True

        return False

'''
Model orc.b with xori rd, rs1, -1 (i.e. not)
'''
class ORCBXORIMacroFusion(SimpleMacroFusion):
    def __init__(self):
        super().__init__("orc.b+not(xori)", "orc.b", "xori")

    def check_if_macrofusion_possible(self, insn1, insn2):
        if not super().check_if_macrofusion_possible(insn1, insn2):
            return False

        if int(insn2.imm) == -1:
            return True

        return False

'''
Model ctz with andi63
'''
class CTZANDI63MacroFusion(SimpleMacroFusion):
    def __init__(self):
        super().__init__("ctz+andi63", "ctz", "andi")

    def check_if_macrofusion_possible(self, insn1, insn2):
        if not super().check_if_macrofusion_possible(insn1, insn2):
            return False

        if int(insn2.imm) == 63:
            return True

        return False


'''
Model sub with rs2 zero (neg) and max
'''
class SUBMAXMacroFusion(SimpleMacroFusion):
    def __init__(self):
        super().__init__("sub(neg)+max", "sub", "max")

    def check_if_macrofusion_possible(self, insn1, insn2):
        if not super().check_if_macrofusion_possible(insn1, insn2):
            return False

        if insn1.rs2 == 'zero':
            return True

        return False


macrofusions = [
    StorePairMacroFusion("sb+sb", 'sb', 'sb'),
    StorePairMacroFusion("sh+sh", 'sh', 'sh'),
    StorePairMacroFusion("sw+sw", 'sw', 'sw'),
    StorePairMacroFusion("sd+sd", 'sd', 'sd'),
    SimpleMacroFusion("lui+addi", "lui", "addi"),
    SimpleMacroFusion("lui+addiw", "lui", "addiw"),
    SimpleMacroFusion("auipc+addi", "auipc", "addi"),
    SimpleMacroFusion("add+ld", "add", "ld"),
    SimpleMacroFusion("add+lw", "add", "lw"),
    SimpleMacroFusion("auipc+ld", "auipc", "ld"),
    SimpleMacroFusion("lui+ld", "lui", "ld"),
    SimpleMacroFusion("slli+srli", "slli", "srli"),
    SimpleMacroFusion("addi+ld", "addi", "ld"),
    SimpleMacroFusion("addi+lw", "addi", "lw"),
    SimpleMacroFusion("addw+lw", "addw", "lw"),
    SimpleMacroFusion("add.uw+lw", "add.uw", "lw"),
    SimpleMacroFusion("sh1add+ld", "sh1add", "ld"),
    SimpleMacroFusion("sh2add+ld", "sh2add", "ld"),
    SimpleMacroFusion("sh3add+ld", "sh3add", "ld"),
    SimpleMacroFusion("sh1add.uw+lw", "sh1add.uw", "lw"),
    SimpleMacroFusion("sh2add.uw+lw", "sh2add.uw", "lw"),
    SimpleMacroFusion("sh3add.uw+lw", "sh3add.uw", "lw"),
    ADDIWLWMacroFusion(),
    SLLI4MacroFusion('add'),
    SLLI4MacroFusion('add.uw'),
    SLLI14MacroFusion('addw'),
    SLLI14MacroFusion('sub'),
    SLLI14MacroFusion('subw'),
    SLLI14MacroFusion('xor'),
    SLLI14MacroFusion('xnor'),
    SLLI14MacroFusion('and'),
    SLLI14MacroFusion('andn'),
    SLLI14MacroFusion('or'),
    SLLI14MacroFusion('orn'),
    SimpleMacroFusion("orc.b+not", "orc.b", "not"),
    ORCBXORIMacroFusion(),
    CTZANDI63MacroFusion(),
]

fusion_opcodes = []

[fusion_opcodes.append(f.opcode1) for f in macrofusions if f.opcode1 not in fusion_opcodes]
[fusion_opcodes.append(f.opcode2) for f in macrofusions if f.opcode2 not in fusion_opcodes]
