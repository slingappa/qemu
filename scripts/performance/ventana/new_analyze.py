import argparse
import json
import os
import subprocess

# Need to export path to mca before running:
# export MCAPATH=<path-to-llvm-mca>

class Parser():
    def __init__(self):
        self.started_bb = False
        return


    def _is_translation_block_marker(self, sline):
        return len(sline) >= 3 and sline[0][0] == "0" and sline[0][1] == "x"


    def _extract_instr_data(self, sline):
        operands = ""
        if len(sline) > 2:
            operands = sline[2]
        return [sline[1], operands]


    def _extract_bb_data(self, sline):
        function_name = "unknown"
        if (len(sline) == 4):
            function_name = sline[3]

        return [sline[1], function_name, sline[0]]


    def parse_line(self, sline):
        if (self.started_bb):
            if self._is_translation_block_marker(sline):
                self.started_bb = False
                return "FINISH_BB", 0, None
            if ((len(sline) == 0) and self.started_bb):
                return "DONE", 0, None
            return "PROCESS", 1, self._extract_instr_data(sline)

        if self._is_translation_block_marker(sline):
            self.started_bb = True
            return "START_BB", 1, self._extract_bb_data(sline)

        return "IGNORE", 1, None


def add_to_dict_item(d, key, value_to_add):
    if (not (key in d.keys())):
        d[key] = 0
    d[key] += value_to_add
    return


def sort_dict_by_value_and_print(d):
    sorted_items_list = sorted(d.items(), key=lambda kv: -kv[1])
    for item in sorted_items_list:
        print(item[0] + ": " + str(item[1]))
    return


class Processor():
    def __init__(self, instr_filename):
        instr_file = open(instr_filename, "r")
        self.instr_to_group_map = json.load(instr_file)
        instr_file.close()

        self.new_opcodes = set()

        self.total_instr_to_count_dict = {}
        self.total_instr_group_to_count_dict = {}

        self.function_instr_to_count_dict = {}
        self.function_instr_group_to_count_dict = {}

        self.function_cycles_dict = {}
        self.bb_cycles_dict = {}

        self.mca_path = os.environ["MCAPATH"]
        self.mca_target_args = (
            "-mtriple=riscv64 " +
            "-mattr=+a,+m,+v,+zba,+zbb,+zbs " +
            "-mcpu=veyron-v2"
        )
        self.mca_nontarget_args = "-iterations=1"
        return


    def _reset_this_bb_counts(self):
        self.this_bb_num_instr = 0

        self.this_bb_instr_to_count_dict = {}
        self.this_bb_instr_group_to_count_dict = {}

        self.this_bb_function_instr_to_count_dict = {}
        self.this_bb_function_instr_group_to_count_dict = {}

        self.this_bb_asm = []
        return


    def _run_mca(self):
        echo_command = "echo"
        if (self.this_bb_num_instr > 1):
            echo_command = echo_command + " -e "
        asm_input = "\n".join(self.this_bb_asm)
        # TODO: consider other alternatives here like "echo -e"
        mca_command = " ".join(
            [
                self.mca_path,
                self.mca_target_args,
                self.mca_nontarget_args,
                "<<",
                "EOF\n",
                asm_input,
                "\nEOF"
            ]
        )
        mca_completed_process = subprocess.run(
            mca_command,
            shell=True,
            capture_output=True,
            text=True
        )
        bb_total_cycles = 0
        if (mca_completed_process.returncode):
            print("mca error, skipping bb starting at " + self.this_bb_start_addr)
            print(mca_command)
            print(mca_completed_process.stderr)
        else:
            mca_out = mca_completed_process.stdout.split("\n")
            total_cycles_str = list(
                filter(
                    lambda s: "Total Cycles:" in s,
                    mca_out
                )
            )[0]
            bb_total_cycles = int(total_cycles_str.split(":")[1])
        return bb_total_cycles


    def start_bb(self, data):
        self.this_bb_start_addr = data[2]
        self.this_bb_instructions_executed = int(data[0])
        self.function_name = data[1]
        self._reset_this_bb_counts()
        return


    def finish_bb(self):
        # TODO: why this_bb_instructions_executed is NOT divisible by this_bb_num_inst?
        this_bb_entry_count = int(self.this_bb_instructions_executed / self.this_bb_num_instr)
        for key in self.this_bb_instr_to_count_dict.keys():
            add_to_dict_item(
                self.total_instr_to_count_dict,
                key,
                self.this_bb_instr_to_count_dict[key] * this_bb_entry_count
            )
        for key in self.this_bb_instr_group_to_count_dict.keys():
            add_to_dict_item(
                self.total_instr_group_to_count_dict,
                key,
                self.this_bb_instr_group_to_count_dict[key] * this_bb_entry_count
            )
        for key in self.this_bb_function_instr_to_count_dict.keys():
            add_to_dict_item(
                self.function_instr_to_count_dict,
                key,
                self.this_bb_function_instr_to_count_dict[key] * this_bb_entry_count
            )
        for key in self.this_bb_function_instr_group_to_count_dict.keys():
            add_to_dict_item(
                self.function_instr_group_to_count_dict,
                key,
                (
                    self.this_bb_function_instr_group_to_count_dict[key]
                    * this_bb_entry_count
                )
            )
        cycles_estimate = self._run_mca()
        add_to_dict_item(
            self.bb_cycles_dict,
            self.this_bb_start_addr,
            cycles_estimate * this_bb_entry_count
        )
        add_to_dict_item(
            self.function_cycles_dict,
            self.function_name,
            cycles_estimate * this_bb_entry_count
        )
        return


    def process_line(self, data):
        self.this_bb_num_instr += 1
        opcode = data[0]
        add_to_dict_item(self.this_bb_instr_to_count_dict, opcode, 1)

        if opcode in self.instr_to_group_map.keys():
            add_to_dict_item(
                self.this_bb_instr_group_to_count_dict,
                self.instr_to_group_map[opcode],
                1
            )
        else:
            self.new_opcodes.add(opcode)
            return

        add_to_dict_item(
            self.this_bb_function_instr_to_count_dict,
            self.function_name + "-" + opcode,
            1
        )
        add_to_dict_item(
            self.this_bb_function_instr_group_to_count_dict,
            self.function_name + "-" + self.instr_to_group_map[opcode],
            1
        )
        self.this_bb_asm.append(" ".join(data))
        return


    def report(self, args):
        if args.total_instr_counts:
            print("Instructions ordered by execution count:")
            sort_dict_by_value_and_print(self.total_instr_to_count_dict)
        if args.total_instr_group_counts:
            print("Instruction groups ordered by execution count:")
            sort_dict_by_value_and_print(self.total_instr_group_to_count_dict)
        if args.function_instr_counts:
            print("Function-instruction pairs ordered by execution count:")
            sort_dict_by_value_and_print(self.function_instr_to_count_dict)
        if args.function_instr_group_counts:
            print("Function-(instruction group) pairs ordered by execution count:")
            sort_dict_by_value_and_print(self.function_instr_group_to_count_dict)
        if args.bb_cycle_counts:
            print("Blocks ordered by total execution cycles estimates")
            sort_dict_by_value_and_print(self.bb_cycles_dict)
        if args.function_cycle_counts:
            print("Functions ordered by total execution cycles estimates")
            sort_dict_by_value_and_print(self.function_cycles_dict)
        if len(self.new_opcodes):
            print("New opcodes which need to be added to instructions.json:")
            print(self.new_opcodes)
        return


def main(args):
    processor = Processor(args.instr_filename)
    parser = Parser()
    collect_file = open(args.filename, "r")
    line = next(collect_file, None)
    while (line):
        sline = line.strip().split()
        status, num_lines_to_skip, data = parser.parse_line(sline)
        if status == "START_BB":
            processor.start_bb(data)
        if status == "FINISH_BB":
            processor.finish_bb()
        if status == "DONE":
            processor.finish_bb()
            break
        if status == "PROCESS":
            processor.process_line(data)

        for i in range(0, num_lines_to_skip):
            line = next(collect_file, None)

    collect_file.close()
    processor.report(args)
    return


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument(
        '--total_instr_counts',
        help='Print total instruction counts',
        default=True
    )
    parser.add_argument(
        '--total_instr_group_counts',
        help='Print total instruction group counts',
        default=True
    )
    parser.add_argument(
        '--function_instr_counts',
        help='Print total instruction counts',
        default=True
    )
    parser.add_argument(
        '--function_instr_group_counts',
        help='Print total instruction counts',
        default=True
    )
    parser.add_argument(
        '--bb_cycle_counts',
        help='Print basic blocks ordered by counts',
        default=True
    )
    parser.add_argument(
        '--function_cycle_counts',
        help='Print functions ordered by counts',
        default=True
    )
    parser.add_argument('--instr_filename', default='instructions.json')
    parser.add_argument('filename')
    args = parser.parse_args()
    main(args);
