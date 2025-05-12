#!/usr/bin/python3
import argparse
import os
import sys
import subprocess
import instructions

class my_dict(dict):
    def __init__(self):
        self = dict()

    def add(self, key, value):
        if key in self.keys ():
            value = value + self.get(key)
            self.update({key:value})
        else:
           self[key] = value

parser = argparse.ArgumentParser (
    description = 'Analyze QEMU collect plugin output')

parser.add_argument('--singletons', help='Print potential singleton blocks',action='store_true')
parser.add_argument('--bb_cycles', help='Print mca cycle estimates for each basic block',action='store_true')
parser.add_argument('--fn_cycles', help='Print mca cycle estimates for each function',action='store_true')
parser.add_argument('--instcounts', help='Insn group to print', action='store_true')
parser.add_argument('--group', help='Insn group to print')
parser.add_argument('--group-verbose', help='Print more details about the group', action='store_true')
parser.add_argument('--groups', help='Print all insn groups', action='store_true')
parser.add_argument('filename')
args = parser.parse_args ()

mca_path = "/home/jlaw/riscv-persist-2/ventana/llvm-project/build/bin/llvm-mca"
mca_target_args = "-mtriple=riscv64  -mattr=+a,+m,+zba,+zbb,+zbs -mcpu=ventana-veyron-v1"
mca_nontarget_args = "-iterations=1"
mca_input_file_name = "mca_input.s"

insn_dict = my_dict()
func_insn_dict = my_dict()
func_dict = my_dict()
func_group_dict = my_dict()
group_dict = my_dict()
addr_to_bb_cycles_dict = my_dict()
func_to_cycles_dict = my_dict()
addr_to_line = my_dict()
fusions = my_dict()
singletons = [(0,0)]
address_targets = []
total_sector_misalign = 0

def parse_asm_from_log_line(line):
    asm_line = line.split()[1:]
    asm_line = " ".join(asm_line)
    return asm_line


def is_translation_block_marker (line):
  "Indicate if LINE is a translation block marker"
  return len(line) >= 2 and line[0] == '0' and line[1] == 'x'

# Read the input file storing each line into a list of lines
# We do various other processing while reading the file just
# because it's convenient during initial reading
def read_collect_file ():
    global total
    global normal
    global compressed
    global total_cycles
    global lines
    global total_sector_misalign

    prev_insn = None
    curr_insn = None

    total = 0
    normal = 0
    compressed = 0
    total_cycles = 0
    lines = []
    with open(args.filename) as file:
        lines = [line.strip() for line in file]

    n_lines = len (lines)
    # Now process each translation block.
    lineno = 0
    first_marker_found = 0
    for line in lines:
        # If we have not found the first translation block marker, then
        # just skip this line if it is not a marker.
        if not first_marker_found and not is_translation_block_marker (line):
            lineno = lineno + 1
            continue

        # Once we've found the first marker, an empty line denotes the
        # end of the data we care about
        if len (line) < 1:
            break

        # First handle translation block marker
        if is_translation_block_marker (line):
            # Note that we've found the first marker
            first_marker_found = 1

            prev_insn = None
            curr_insn = None

            # <address> <total count> <percentage> <name>
            # First extract the total count and function name (if known)
            bb_start_addr = line.split()[0]

            # Creating a mapping from the block's start address to its
            # line in the output file
            addr_to_line.add (int (bb_start_addr, 0), lineno)

            count = int(line.split ()[1])
            if line.endswith("%"):
                function = 'unknown'
            else:
                function = line.split ()[3]

            # The plugin gives us the total dynamic instruction count for the
            # block.  To get the per-instruction count, we have to know how
            # many instructions are in the block.  So walk forward counting
            # until we find the next marker.  That tells us how many instructions
            # are in the block
            #
            # We also track the address of the next instruction.  This is helpful
            # during singleton detection
            end = lineno + 1
            n_insns = 0
            sector_misalign = 0
            next_addr = int(bb_start_addr, 0)
            while end < n_lines and len(lines[end]) != 0 and not is_translation_block_marker (lines[end]):
                curr_addr = next_addr
                next_addr += len (lines[end].split()[0]) / 2
                if (int (curr_addr) & ~0x7f) != (int (next_addr) & ~0x7f):
                    sector_misalign = int (sector_misalign) + 1
                end = end + 1

            n_insns = end - lineno - 1

            # Now we can downscale the total count by the number of instructions
            count  = int (count / n_insns)
            total_sector_misalign = total_sector_misalign + int (sector_misalign) * int (count)

            # Estimate number of cycles for this bb, by feeding all the instruction to llvm-mca
            if args.bb_cycles or args.fn_cycles:
                this_bb_instructions = list(
                 map(
                     lambda line: parse_asm_from_log_line(line),
                     lines[lineno + 1 : end]
                 )
                )

                mca_input_file = open(mca_input_file_name, "w")
                mca_input_file.write("\n".join(this_bb_instructions))
                mca_input_file.close()

                mca_completed_process = subprocess.run(
                    " ".join(
                        [
                            mca_path,
                            mca_target_args,
                            mca_nontarget_args,
                            mca_input_file_name
                        ]
                    ),
                    shell=True,
                    capture_output=True,
                    text=True
                )
                if (mca_completed_process.returncode):
                    print("mca error, skipping bb starting at " + bb_start_addr)
                    print(mca_completed_process.stderr)
                else:
                    mca_out = mca_completed_process.stdout.split("\n")
                    total_cycles_str = list(
                        filter(
                            lambda s: "Total Cycles:" in s,
                            mca_out
                        )
                    )[0]
                    bb_total_cycles = int(total_cycles_str.split(":")[1]) - 2
                    bb_total_cycles *= count
                    addr_to_bb_cycles_dict.add(bb_start_addr, bb_total_cycles)
                    func_to_cycles_dict.add(function, bb_total_cycles)
                    total_cycles += bb_total_cycles

            # Note we haven't changed the iterator, so we'll re-process each line
            # in the block below
        else:
            x = line.split ()
#            if (len (x[0]) == 8):
#                normal = normal + count;
#            elif (len (x[0]) == 4):
#                compressed = compressed + count;
#            else:
#                print ("Instruction with unknown length: ", line)

            insn_dict.add (x[0], count)
            func_dict.add (function, count)
            func_insn_dict.add (function + '-' + x[0], count)
            func_group_dict.add (function + '-' + instructions.insn_group_dict[x[0]], count)
            if not x[0] in instructions.insn_group_dict:
                print ('Instruction not found in dictionary :', x[0])
            else:
                group_dict.add (instructions.insn_group_dict[x[0]], count)
            total = total + count

            if x[0] in instructions.fusion_opcodes:
                curr_insn = instructions.parse_fusable_insn(x)
            else:
                curr_insn = None

            if prev_insn is not None and curr_insn is not None:
                for fusion in instructions.macrofusions:
                    if fusion.check_if_macrofusion_possible(prev_insn, curr_insn):
                        fusions.add(fusion.name, 1)
                        break

            prev_insn = curr_insn

            # We key singleton block detection on a conditional branch
            # around a single instruction.  Those will be in the cbr
            # group with an offset of 2 or 4 depending on the size of
            # the branch instruction itself
            if instructions.insn_group_dict[x[0]] == 'cbr':
                offset = x[1].split (',')[0]
                # We should also check for offset 6 here so that we catch the
                # case of jumping over a 4 byte instruction.  We'll need a
                # better way to avoid the false positives in that case.
                if offset == '4':
                    singletons.append ((end, int (next_addr)))

        lineno = lineno + 1

subprocess.run(
    "rm " + mca_input_file_name,
    shell=True,
    capture_output=True,
    text=True
)

read_collect_file ()

print ('  Total Instructions :', f"{total:,}")
print ('  Normal Instructions :', f"{normal:,}")
print ('  Compressed Instructions :', f"{compressed:,}")
print ('Total Cycles :', f"{total_cycles:,}")
print ('Total Cycles :', f"{total_cycles:,}")
print ('Total Sector Misaligns :', f"{total_sector_misalign:,}")

if args.instcounts:
    print ('Instruction Counts:')
    for k, v in sorted(insn_dict.items(), key=lambda item: item[1], reverse=True):
        print (k.rjust(18),  f"{v:,}")

if args.fn_cycles:
    print ('Functions Ordered by Cycle Counts:')
    for k, v in sorted(func_to_cycles_dict.items(), key=lambda item: item[1], reverse=True):
        print (k.rjust(18), f"{v:,}")

if args.bb_cycles:
    print ('Basic Blocks Ordered by Cycle Counts:')
    for k, v in sorted(addr_to_bb_cycles_dict.items(), key=lambda item: item[1], reverse=True):
        print (k.rjust(18), f"{v:,}")

if args.groups:
    print ('Instruction Groups:')
    for k, v in sorted(group_dict.items(), key=lambda item: item[1], reverse=True):
        print (k.rjust(18), f"{v:,}")
#        print (k.rjust(18), f"{v:,}", (v / total) * 100)
    print ('Fusions:')
    for k, v in sorted(fusions.items(), key=lambda item: item[1], reverse=True):
        print (k.rjust(18), "-", f"{v:,}")

if args.group:
    print ('Instruction Group:')
    for k, v in sorted(group_dict.items(), key=lambda item: item[1], reverse=True):
        if k == args.group:
            print (k.rjust(18), f"{v:,}")


# Analyze the singletons and dump any that look like if-conversion opportunities
if args.singletons:
    print ('\nPotential single block insns:')

    # These are potential branches around singletons.
    # We looked for conditional branches to .+2 or .+4.
    for i, x in singletons:

        # We have an empty element at the beginning, ignore it
        if i == 0:
            continue

        # This is the target address of the branch
        target = int (lines[i-1].split ()[4], 0)

        # See if we have a mapping at the fallthru address
        if x in addr_to_line:
            fallthru = addr_to_line[x]
        else:
            # This can happen if the branch is always taken, it's still a good
            # candidate, but it's harder to analyze as we don't know the instruction
            # we skipping over.
            print ('    Unable to find fallthru block in collect data @line', i)
            print ('        ', lines[i-1])
            continue

        insn = lines[fallthru+1].split ()[1]
        group = instructions.insn_group_dict[insn]
        if not (group == 'branches' or group == 'cbr' or group == 'jumps' or group == 'ind_jumps' or group == 'loads' or group == 'stores' or group == 'FP special' or group == "FP load"):
            print ('    Singleton: Branch @line:', i, 'Skipped insn @line', fallthru+2)
            print ('        ', lines[fallthru+1])


#for k, v in sorted(func_group_dict.items(), key=lambda item: item[1], reverse=True):
#    print (k, v)


#for k, v in sorted(func_group_dict.items(), key=lambda item: item[1], reverse=True):
#    print (k, v)
