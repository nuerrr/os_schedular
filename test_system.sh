#!/bin/bash

# OS Scheduler Testing and Validation Script
# This script tests all components systematically

echo "========================================"
echo "OS SCHEDULER COMPREHENSIVE TEST SUITE"
echo "========================================"

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

# Test results tracking
TESTS_PASSED=0
TESTS_FAILED=0
CRITICAL_FAILURES=0

# Function to print test status
print_test_result() {
    if [ $1 -eq 0 ]; then
        echo -e "${GREEN}âœ“ PASSED${NC}: $2"
        ((TESTS_PASSED++))
    else
        echo -e "${RED}âœ— FAILED${NC}: $2"
        ((TESTS_FAILED++))
        if [ "$3" = "CRITICAL" ]; then
            ((CRITICAL_FAILURES++))
        fi
    fi
}

# Function to check if file exists and is not empty
check_file() {
    if [ -f "$1" ] && [ -s "$1" ]; then
        return 0
    else
        return 1
    fi
}

echo -e "${BLUE}Phase 1: Environment Check${NC}"
echo "----------------------------------------"

# Check if we're in WSL/Linux environment
if [[ "$OSTYPE" == "linux-gnu"* ]] || grep -q Microsoft /proc/version 2>/dev/null; then
    print_test_result 0 "Linux/WSL environment detected"
else
    print_test_result 1 "Not running on Linux/WSL" "CRITICAL"
fi

# Check for required tools
command -v gcc >/dev/null 2>&1
print_test_result $? "GCC compiler available"

command -v make >/dev/null 2>&1  
print_test_result $? "Make utility available"

echo -e "\n${BLUE}Phase 2: Source Code Validation${NC}"
echo "----------------------------------------"

# Check if all required source files exist
for file in headers.h process_generator.c scheduler.c process.c clk.c test_generator.c Makefile; do
    if [ -f "$file" ]; then
        print_test_result 0 "Source file $file exists"
    else
        print_test_result 1 "Missing source file: $file" "CRITICAL"
    fi
done

echo -e "\n${BLUE}Phase 3: Compilation Tests${NC}"
echo "----------------------------------------"

# Clean previous builds
make clean >/dev/null 2>&1

# Test compilation
echo "Attempting compilation..."
if make build >/dev/null 2>&1; then
    print_test_result 0 "All files compile successfully"
else
    print_test_result 1 "Compilation failed" "CRITICAL"
    echo "Compilation errors:"
    make build
fi

# Check if executables were created
for exe in process_generator.out clk.out scheduler.out process.out test_generator.out; do
    if [ -f "$exe" ]; then
        print_test_result 0 "Executable $exe created"
    else
        print_test_result 1 "Missing executable: $exe" "CRITICAL"
    fi
done

# Check if executables are executable
for exe in *.out; do
    if [ -x "$exe" ]; then
        print_test_result 0 "$exe is executable"
    else
        chmod +x "$exe"
        print_test_result 1 "$exe permissions fixed"
    fi
done

echo -e "\n${BLUE}Phase 4: File Format Tests${NC}"
echo "----------------------------------------"

# Test process file generation
echo "5" | ./test_generator.out >/dev/null 2>&1
check_file "processes.txt"
print_test_result $? "Test generator creates processes.txt"

# Check format of generated file
if [ -f "processes.txt" ]; then
    # Check if header line exists
    if grep -q "^#" processes.txt; then
        print_test_result 0 "processes.txt has proper header"
    else
        print_test_result 1 "processes.txt missing header"
    fi
    
    # Check tab separation
    if grep -q $'\t' processes.txt; then
        print_test_result 0 "processes.txt uses tab separation"
    else
        print_test_result 1 "processes.txt not tab-separated"
    fi
fi

echo -e "\n${BLUE}Phase 5: Integration Tests${NC}"
echo "----------------------------------------"

# Create a simple test file for controlled testing
cat > test_simple.txt << EOF
#id	arrival	runtime	priority
1	1	3	5
2	3	2	3
EOF

mv test_simple.txt processes.txt

echo "Testing with controlled input..."

# Test each scheduling algorithm
for alg in 1 2 3; do
    echo "Testing algorithm $alg..."
    
    # Clean up previous run
    rm -f scheduler.log scheduler.perf
    
    # Create input for algorithm selection
    if [ $alg -eq 3 ]; then
        # Round Robin - need quantum
        input_data="$alg\n2\n"
    else
        input_data="$alg\n"
    fi
    
    # Run with timeout to prevent hanging
    timeout 30 bash -c "echo -e '$input_data' | ./process_generator.out" >/dev/null 2>&1
    result=$?
    
    if [ $result -eq 0 ]; then
        print_test_result 0 "Algorithm $alg runs without crashing"
        
        # Check output files
        check_file "scheduler.log"
        print_test_result $? "scheduler.log created for algorithm $alg"
        
        check_file "scheduler.perf" 
        print_test_result $? "scheduler.perf created for algorithm $alg"
        
        # Check log file format
        if [ -f "scheduler.log" ]; then
            if grep -q "At time" scheduler.log && grep -q "started\|stopped\|resumed\|finished" scheduler.log; then
                print_test_result 0 "scheduler.log has correct format for algorithm $alg"
            else
                print_test_result 1 "scheduler.log format incorrect for algorithm $alg"
            fi
        fi
        
        # Check performance file format  
        if [ -f "scheduler.perf" ]; then
            if grep -q "CPU utilization" scheduler.perf && grep -q "Avg WTA" scheduler.perf; then
                print_test_result 0 "scheduler.perf has correct format for algorithm $alg"
            else
                print_test_result 1 "scheduler.perf format incorrect for algorithm $alg"
            fi
        fi
        
    elif [ $result -eq 124 ]; then
        print_test_result 1 "Algorithm $alg test timed out"
    else
        print_test_result 1 "Algorithm $alg crashed or failed"
    fi
    
    # Clean up processes
    pkill -f "scheduler.out" 2>/dev/null
    pkill -f "clk.out" 2>/dev/null
    pkill -f "process.out" 2>/dev/null
    sleep 1
done

echo -e "\n${BLUE}Phase 6: Resource Management Tests${NC}"
echo "----------------------------------------"

# Check for any lingering processes
scheduler_procs=$(pgrep -f "scheduler.out" | wc -l)
clock_procs=$(pgrep -f "clk.out" | wc -l)
process_procs=$(pgrep -f "process.out" | wc -l)

if [ $scheduler_procs -eq 0 ] && [ $clock_procs -eq 0 ] && [ $process_procs -eq 0 ]; then
    print_test_result 0 "No lingering processes"
else
    print_test_result 1 "Lingering processes detected (S:$scheduler_procs, C:$clock_procs, P:$process_procs)"
    # Clean them up
    pkill -f "scheduler.out" 2>/dev/null
    pkill -f "clk.out" 2>/dev/null  
    pkill -f "process.out" 2>/dev/null
fi

# Check for shared memory cleanup
ipcs -m | grep -q "0x0000012c"
if [ $? -ne 0 ]; then
    print_test_result 0 "Shared memory cleaned up"
else
    print_test_result 1 "Shared memory not cleaned up"
    # Clean it up
    ipcs -m | grep "0x0000012c" | awk '{print $2}' | xargs -r ipcrm -m
fi

# Check for message queues cleanup
ipcs -q | grep -q "0x00000190\|0x000001f4"
if [ $? -ne 0 ]; then
    print_test_result 0 "Message queues cleaned up"
else
    print_test_result 1 "Message queues not cleaned up"
    # Clean them up
    ipcs -q | grep -E "0x00000190|0x000001f4" | awk '{print $2}' | xargs -r ipcrm -q
fi

echo -e "\n${BLUE}Phase 7: WSL Compatibility Tests${NC}"
echo "----------------------------------------"

# Test WSL-specific issues
if grep -q Microsoft /proc/version 2>/dev/null; then
    echo "Running WSL-specific tests..."
    
    # Check if shared memory works in WSL
    if [ -f "/proc/sys/kernel/shmmax" ]; then
        print_test_result 0 "WSL shared memory support available"
    else
        print_test_result 1 "WSL shared memory may have issues"
    fi
    
    # Check message queue support
    if [ -f "/proc/sys/kernel/msgmax" ]; then
        print_test_result 0 "WSL message queue support available"
    else
        print_test_result 1 "WSL message queue may have issues"
    fi
else
    print_test_result 0 "Running on native Linux (not WSL)"
fi

echo -e "\n${YELLOW}========================================"
echo "           TEST SUMMARY"
echo -e "========================================${NC}"
echo -e "Tests Passed: ${GREEN}$TESTS_PASSED${NC}"
echo -e "Tests Failed: ${RED}$TESTS_FAILED${NC}"
echo -e "Critical Failures: ${RED}$CRITICAL_FAILURES${NC}"

if [ $CRITICAL_FAILURES -eq 0 ] && [ $TESTS_FAILED -eq 0 ]; then
    echo -e "\n${GREEN}ðŸŽ‰ ALL TESTS PASSED! System is ready for use.${NC}"
    exit 0
elif [ $CRITICAL_FAILURES -eq 0 ]; then
    echo -e "\n${YELLOW}âš ï¸  System functional with minor issues.${NC}"
    exit 1
else
    echo -e "\n${RED}âŒ CRITICAL FAILURES DETECTED! System may not work properly.${NC}"
    exit 2
fi