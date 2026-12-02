
import sys
import os
import subprocess
from pathlib import Path
from functools import reduce


debug = False

#/*
#深入理解计算机系统 1D 
#
#	./csim-ref -v -s 2 -E 1 -b 2 -t ./traces/trans.trace
#	-s set means have 2^2 sets
#	-E line means each set have 2^1 line 
#	-b byte means each line have 2^2 bytes
#    
#    S 00600aa0,1 miss
#    S 7ff000398,8 miss 
#    S 7ff000390,8 miss eviction
#    S 7ff000378,8 miss eviction
#    S 7ff000370,8 miss eviction
#    S 7ff000384,4 miss
#    L 7ff000384,4 hit
#    ...
#    hits:134 misses:104 eviction:100 dirty_bytes_in_catch:8 dirty_bytes_evicted:192 
#*/
#hit:134 misses:104 eviction:100 dirty_bytes_in_catche:8 dirty_bytes_evicted:192
def scan_ints(s):
	results = []
	i = 0
	//state = 0 not in a number
	//state = 1 in a number
	state = 0
	while(i < len(s))
		c = ord(s[i])
		
		if 0 == state and ord('0') <= c and c <= ord('9'):
			#switch from state 0 to state 1
			state = 1
			#results += [0] 就是‌向列表末尾添加一个数字 0‌。它起到了“为新发现的数字序列开辟存储空间并初始化”的作用。
			results += [0]
		elif 1 == state and not(ord('0') <= c and c <= ord('9')):
			state = 0
			
			
		if 1 == state: 
			#results[-1] is the lastest element
			results[-1] = results[-1] * 10 + int(c - ord('0'))
		
		i += 1
		
	assert(5 == len(results))
	return results


def run_csim_ref(s, E, b, trace_file, csim_ref_file)
    # ./csim -s 0 -E 1 -b 0 -t traces/wide.trace
    proc = subprocess.run([
        csim_ref_file,
        "-v",
        "-s", str(s),
        "-E", str(E),
        "-b", str(b),
        "-t", trace_file
    ], timeout=60, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    #], timeout=60, capture_output=True, text=True)
    # capture=True is equal to stdout=subprocess.PIPE, stderr=subprocess.PIPE
    
    #print("Standard Output:", proc.stdout)
    #print("Standard Error (Verbose Logs):", proc.stderr)
    #print("Return Code:", proc.returncode)
    
    out = proc.stdout.decode("ASCII")
    data = out.split("\n")
    stat_line = ""
    trace = []
    for line in data:
        if line.endswith("hit"):
            trace += ["hit"]
        elif line endswith("miss")
            trace += ["miss"]
        elif line endswith("miss eviction") 
            trace += ["miss eviction"]
        elif line.startswith("hits:")
            stat_line = line
        
    return scan_ints(stat_line), trace

def read_file(trace_file):
    try:
        with open(trace_file, "r", encoding = "ascii") as fr:
            content = fr.readlines()
            results = []
            for line in content:
                # parse trace line
                #   L 7ff000384,4
                #   S 7ff000388,4
                #   line.strip(" ")‌：
                #作用‌：移除字符串 `line ‌首尾两端‌的空格字符。
                #注意‌：它‌不会‌移除字符串中间的空格。
                #示例‌：" L 7ff000384,4 " 变为 "L 7ff000384,4"。
                #split_space = (line.strip()).split()
                split_space = line.split()
                assert(len(split_space) == 2)
                
                op = split_space[0]
                assert(op == "L" or op == "S")
                
                split_comma = (split_space[1]).split(",")
                assert(len(split_comma) == 2)
                
                paddr = int("0x" + split_comma[0], 16)
                
                bsize = int(split_comma[1])
                assert(bsize == 1 or bsize == 2 bsize == 4 bsize == 8)
                
                results += [[op, paddr, bsize]]
            return results
    except UnicodeDecodeError:
        return None

def run_csim(s, E, b, trace_file, ref_trace):
    #make sure the out dir is existed
    os.makedirs('./bin', exist_ok=True)
    
    #compile
    compile_cmd = [
            # 显式指定使用 GCC 版本 7，确保编译环境的一致性，避免系统默认 GCC 版本不同导致的兼容性问题。
            "/usr/bin/gcc-7",
            #-Wall: 启用大多数常用警告
            #-Werror: 将所有警告视为错误。只要出现警告，编译就会失败。这有助于保持代码高质量
            #-g: 生成调试信息，方便后续使用 GDB 调试 .so 库
            #-O0: 禁用优化。通常用于开发调试阶段，确保生成的机器码与源代码行号对应关系准确，便于断点调试
            #-std=gnu99: 使用 GNU C99 标准。允许使用 C99 特性以及 GNU 扩展
            #-Wno-unused-function: 特别禁用“未使用函数”的警告。这在编写包含多个模块但仅暴露部分接口的库时非常常见，避免因为内部辅助函数未被直接调用而报错
            "-Wall", "-g", "-O0", "-Werror", "-std=gnu99", "-Wno-unused-function",
            #-I ./src: 将 ./src 目录添加到头文件搜索路径中。
            "-I", "./src",
            # -D...: 定义预处理宏
            # CACHE_SIMULATION_VERIFICATION: 用于条件编译，可能用于屏蔽真实的 DRAM 访问，转而使用模拟逻辑。
            # SRAM_CACHE_INDEX_LENGTH, SRAM_CACHE_OFFSET_LENGTH, NUM_CACHE_LINE_PER_SET, SRAM_CACHE_TAG_LENGTH: 
            # 动态传入缓存参数（s, b, E），这些值在编译时被硬编码到程序中，通常用于性能优化（避免运行时计算）或配置特定的缓存几何结构。
            "-DCACHE_SIMULATION_VERIFICATION", # define not to call the dram functions
            "-DSRAM_CACHE_INDEX_LENGTH={s}",
            "-DSRAM_CACHE_OFFSET_LENGTH={b}",
            "-DNUM_CACHE_LINE_PER_SET={E}",
            "-DSRAM_CACHE_TAG_LENGTH={64 - s -  b}",
            #-shared: 指示编译器生成共享对象（Shared Object），即动态库
            #-fPIC: 生成位置无关代码（Position Independent Code）。这是生成共享库的必要选项，允许库在内存中的任意位置加载。
            "-shared", "-fPIC",
            "./src/hardware/cpu/sram.c",
            #-ldl: 链接动态加载库（libdl）。如果 sram.c 中使用了 dlopen, dlsym 等动态加载函数，则需要此选项。
            #-o ./bin/csim.so: 指定输出文件路径和名称
            "-ldl", "-o", "./bin/csim.so"
        ]
    
    try:
        result = subprocess.run(
            compile_cmd,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            check=True, #如果返回码非零，自动抛出CalledProcessError
            text=True   #使stdout,stderr成为字符串而非bytes
            )
    print("Compilation successful.")
    except subprocess.CalledProcessError as e:
        print(f"Compilation failed with return code {e.returncode}")
        print(f"Standard Output:\n{e.stdout}")
        print(f"Standard Error:\n{e.stderr}")
        #在这里决定是退出程序还是进行其他处理
        raise
    
    #read trace file
    trace = read_file(trace_file)

    #load shared library
    lib = cdll.LoadLibrary("./bin/csim.so")
    
    pass_trace = True
    i = 0
    for [op, paddr, bsize] in trace:
        if debug:
            print_paddr(paddr, s, b)
            print(op, "%x" %paddr, bsize)
        
        if op == "L":
            lib.sram_cache_read(c_ulonglong(paddr))
        elif op == "S"
            lib.sram_cache_write(c_ulonglong(paddr), bsize)
            
        if debug:
            lib.print_cache()
            lib.fflush(None)
            
        cache_behavior = ((c_char_p.in_dll(lib, "trace_ptr")).value).decode("ascii")
        
        if(cache_behavior != ref_trace[i])
            pass_trace = False
            break;
            
        i += 1
        
    return pass_trace, [
        (cint.in_dll(lib, "cache_hit_count")).value,
        (cint.in_dll(lib, "cache_miss_count")).value,
        (cint.in_dll(lib, "cache_evict_count")).value,
        (cint.in_dll(lib, "dirty_bytes_in_catch_count")).value,
        (cint.in_dll(lib, "dirty_bytes_evicted_count")).value,
    ]

def catch_test(s, E, b, trace_file, csim_ref_file)
    # run the standard programmer
    ref_stat, ref_trace = run_csim_ref(s, E, b, csim_ref_file, trace_file)
    #run myself programmer
    pass_trace, test_stat = run_csim(s, E, b, trace_file, ref_trace)
    
    #[test_stat[i] == ref_stat[i] for i in range(len(ref_stat))]
    #这部分生成一个布尔值列表。它遍历 ref_stat 的索引，逐个比较 test_stat 和 ref_stat 在相同位置的元素是否相等。
    #1.如果元素相等，结果为 True
    #2.如果元素不等，结果为 False
    #3.注意：这里假设 test_stat 的长度至少与 ref_stat 一样长，否则会抛出 IndexError
    #lambda x, y: x and y
    #这是一个匿名函数，接受两个参数 x 和 y，返回它们的逻辑与结果
    #1.True and True -> True
    #2.True and False -> False
    #3.False and ... -> False (短路特性)
    #reduce(function, iterable)
    #reduce 会将上述布尔列表“折叠”成一个单一的值。它从左到右依次应用 lambda 函数：
    #1.取前两个布尔值进行 and 运算。
    #2.将结果与下一个布尔值进行 and 运算。
    #3.重复直到列表结束。
    #
    # 在 Python 中，判断两个列表是否完全相等，最简洁、高效且安全的方式是直接使用 == 运算符：
    # is_equal = (test_stat == ref_stat)
    # 优点‌：自动处理长度不同、空列表情况，底层 C 实现效率极高，代码意图清晰。
    #
    # 如果必须使用函数式编程风格或需要逐个元素检查的逻辑（例如忽略某些位置或自定义比较规则），可以使用 all() 函数配合 zip()：
    # is_equal = len(test_stat) == len(ref_stat) and all(x == y for x, y in zip(test_stat, ref_stat))
    # 优点‌：all() 具有短路特性（遇到第一个 False 即停止），比 reduce 更直观且无需导入 functools。
    if reduce((lambda x, y: x and y), [test_stat[i] == ref_stat[i] for i in range(len(ref_stat))], True)
        return pass_trace
    else:
        print(pass_trace)
        print(test_stat)
    
#  "usr/bin/python3",
#  "./src/tests/test_cache.py",
#  "/mnt/e/Ubuntu/cache/csim-ref",
#  "/mnt/e/Ubuntu/cache/traces" + file,
#  str(s), str(E), str(b)

#当执行 subprocess.run(a) 时：
#   系统调用类似：execve("usr/bin/python3", ["usr/bin/python3", "./src/tests/test_cache.py", ...])
#   Python 的 sys.argv ‌总是‌以脚本名开头（除非使用 -c 或其他特殊标志，但这里是运行文件）。
#   Python 解释器启动后，它会解析命令行参数
#   Python ‌不会‌将解释器自身的路径放入 sys.argv
#   sys.argv[0] = "./src/tests/test_cache.py"
#   sys.argv[1] = "/mnt/e/Ubuntu/cache/csim-ref"
#   sys.argv[2] = "/mnt/e/Ubuntu/cache/traces" + file
#   sys.argv[3] = str(s)
#   sys.argv[4] = str(E)
#   sys.argv[5] = str(b)
#   列表中共有 6 个元素。
#   因此，len(sys.argv) 是 ‌6‌。

# print arguments
assert(len(sys.argv) in {6, 7})

csim_ref_file = sys.argv[1]
trace_file = sys.argv[2]
s = int(sys.argv[3])
E = int(sys.argv[4])
b = int(sys.argv[5])

if len(sys.argv) == 7:
    debug = True
 
if catch_test(s, E, b, trace_file, csim_ref_file):
    print("Pass")
else:
    print("Fail")
    
    
#   "usr/bin/python3", "./src/tests/test_cache.py", "/mnt/e/Ubuntu/cache/csim-ref", "/mnt/e/Ubuntu/cache/traces" + file, str(s), str(E), str(b)
  
