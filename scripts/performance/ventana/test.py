import subprocess

EXPECTED = [
    "Instructions ordered by execution count:",
    "lui: 6",
    "or: 5",
    "add: 3",
    "sext.w: 3",
    "andn: 3",
    "ret: 3",
    "lbu: 2",
    "sh1add: 2",
    "beqz: 2",
    "bne: 2",
    "Instruction groups ordered by execution count:",
    "alu: 9",
    "logical: 8",
    "cbr: 4",
    "extensions: 3",
    "jumps: 3",
    "loads: 2",
    "shadd: 2",
    "Function-instruction pairs ordered by execution count:",
    "test0-lui: 6",
    "test0-add: 3",
    "test0-sext.w: 3",
    "test0-andn: 3",
    "test0-or: 3",
    "test0-ret: 3",
    "test1-lbu: 2",
    "test1-sh1add: 2",
    "test1-beqz: 2",
    "test1-or: 2",
    "test1-bne: 2",
    "Function-(instruction group) pairs ordered by execution count:",
    "test0-alu: 9",
    "test0-logical: 6",
    "test1-cbr: 4",
    "test0-extensions: 3",
    "test0-jumps: 3",
    "test1-loads: 2",
    "test1-shadd: 2",
    "test1-logical: 2",
    "Blocks ordered by total execution cycles estimates",
    "0x000000000001d3b2: 15",
    "0x0000000000021ede: 14",
    "0x0000000000021ed6: 8",
    "Functions ordered by total execution cycles estimates",
    "test1: 22",
    "test0: 15"
]

if __name__ == "__main__":
    test_command = " ".join(
        [
            "python",
            "new_analyze.py",
            "test.collect",
        ]
    )
    test_completed_process = subprocess.run(
        test_command,
        shell=True,
        capture_output=True,
        text=True
    )
    failed = False
    message = ""
    if (test_completed_process.returncode):
        print(test_completed_process.stderr)
        assert False, "test failed!"
    else:
        test_out = test_completed_process.stdout.split("\n")
        test_out = list(
            filter(
                lambda x: x != "",
                test_out
            )
        )
        num_lines = len(test_out)
        assert num_lines == len(EXPECTED), "test failed!"
        for i in range(0, num_lines):
            if (test_out[i] != EXPECTED[i]):
                print("Expected:")
                print(EXPECTED[i])
                print("Got:")
                print(test_out[i])
                assert False, "test failed!"

    print("Success!")
