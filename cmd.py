
import sys, os, subprocess, argparse, math, json
from pathlib import Path
from functools import reduce


parser = argparse.ArgumentParser()
parser.add_argument("-b", "--build", help="Build the target module.")
parser.add_argument("-t", "--test", help="Test the target module.")
parser.add_argument("-d", "--debug", help="Debug the target module.")
parser.add_argument("-m", "--memcheck", help="Check the memory of the target module.")
parser.add_argument("--hex", help="Convert ascii word to hex 64 numbers.")
parser.add_argument("--clean", action="store_true", help="Clean the unused files.")
parser.add_argument("--count", action="store_true", help="Count the lines of source code.")
parser.add_argument("--format", action="store_true", help="Format the lines of source code.")
parser.add_argument("--copyright", action="store_true", help="Add copyright info to source code.")
parser.add_argument("--csim", action="store_true", help="Check and verify the cache module.")
args = parser.parse_args()

# print arguments
i = 0
for argv in sys.argv:
    print("[", i, "] ", argv)
    i += 1
print("================")

def load_config():
    filename = "./config.json"
    content = open(filename, "r", encoding="utf-8").read()
    js = json.loads(content)
    return js

# file headers contains copyright information
def make_build_directory():
    if not os.path.isdir("./bin/"):
        os.mkdir("./bin/")
    if not os.path.isdir("./files/swap/"):
        os.makedirs("./files/swap/")

def run_recursive(obj):
    if isinstance(obj, list):
        if len(obj) > 0:
            all_childs_string = reduce(
                lambda x, y: x and y, 
                list(map(lambda x: isinstance(x, str), obj)))
            list_childs = list(filter(lambda x: isinstance(x, list), obj))
            if all_childs_string:
                # a list of strings -- command
                print(" ".join(obj))
                subprocess.run(obj)
            elif len(list_childs) > 0:
                for child in list_childs:
                    run_recursive(child)

def execute(module, component):
    make_build_directory()
    config = load_config()
    if not module in config:
        print("input the correct build module:", config.keys())
        exit()
    if not component in config[module]:
        print("target module '" + module + "' does not have the '" + component + "' component.\nplease check.")
        exit()
    # find all list of strings and execute
    assert(component in {"build", "test", "debug", "memcheck"})
    run_recursive(config[module][component])

def cache_verify():
    make_build_directory()
    #the path where store standard programmer is must be the actual place in your computer
    csim_ref_file = "/mnt/e/Ubuntu/cache/csim-ref"
    trace_dir = "mnt/e/Ubuntu/cache/traces"
    
    assert(os.path.isfile(csim_ref_file))
    assert(os.path.isdir(trace_dir))
    
    test_cases = [
        # s E b
        [   2,  1,  2,  "wide.trace"],
        [   3,  2,  2,  "load.trace"],
        [   1,  1,  1,  "yi2.trace"],
        [   4,  2,  4,  "yi.trace"],
        [   2,  1,  4,  "dave.trace"],
        [   2,  1,  3,  "trans.trace"],
        [   2,  2,  3,  "trans.trace"],
        [   14, 1024,3, "trans.trace"],
        [   5,  1,  5,  "trans.trace"],
        [   5,  1,  5,  "long.trace"],
    ]
    
    for [s, E, b, file] in test_cases:
        #need to reload shared library for each test fun
        #thus we start a new process
        a = [
            "usr/bin/python3",
            "./src/tests/test_cache.py",
            "/mnt/e/Ubuntu/cache/csim-ref",
            "/mnt/e/Ubuntu/cache/traces" + file,
            str(s), str(E), str(b)
        ]
        print(" ".join(a))
        subprocess.run(a)
    
#main
# assert(len(sys.argv) >= 2)    
# operation = sys.argv[1].lower()
    
if args.build:
    execute(args.build, "build")   
elif args.test:
    execute(args.test, "test")
elif args.debug:
    execute(args.debug, "debug")
elif args.csim == True:
    cache_verify()

