#!/bin/bash

# BusyWait定时器优化测试脚本

echo "==================== BusyWait定时器自动优化测试 ===================="
echo ""

# 检查权限
if [[ $EUID -ne 0 ]]; then
   echo "警告: 需要root权限才能进行完整的自动优化"
   echo "当前将以普通用户权限运行，部分优化功能可能无法使用"
   echo ""
else
   echo "✓ 检测到root权限，将启用完整的自动优化功能"
   echo ""
fi

# 编译测试程序
echo "正在编译BusyWait定时器测试程序..."
cd /home/djh/work/AlgoFw_Proj/Algo_Demo

gcc -o test_busywait_optimized \
    main.c platform/platform_10k_busywait.c \
    -lm -lpthread -lrt -DDEBUG_TIMER_JITTER

if [ $? -ne 0 ]; then
    echo "❌ 编译失败"
    exit 1
fi

echo "✓ 编译成功"
echo ""

# 显示测试前的系统状态
echo "==================== 测试前系统状态 ===================="
echo "CPU核心数: $(nproc)"
echo "当前负载: $(uptime | awk -F'load average:' '{print $2}')"

# 显示CPU10的当前状态
if [ -f "/sys/devices/system/cpu/cpu10/cpufreq/scaling_governor" ]; then
    echo "CPU10调度策略: $(cat /sys/devices/system/cpu/cpu10/cpufreq/scaling_governor)"
else
    echo "CPU10调度策略: 不可用"
fi

# 显示irqbalance状态
if systemctl is-active --quiet irqbalance 2>/dev/null; then
    echo "irqbalance服务: 运行中"
elif service irqbalance status >/dev/null 2>&1; then
    echo "irqbalance服务: 运行中"
else
    echo "irqbalance服务: 未运行"
fi

echo ""

# 运行测试
echo "==================== 开始BusyWait定时器测试 ===================="
echo "测试时长: 10秒"
echo "注意: BusyWait方案将占用CPU10核心100%的资源"
echo ""

# 启动CPU使用率监控
monitor_cpu() {
    while true; do
        if command -v top >/dev/null 2>&1; then
            cpu_usage=$(top -bn1 | grep "Cpu(s)" | awk '{print $2}' | cut -d'%' -f1)
            echo "系统CPU使用率: ${cpu_usage}%"
        fi
        sleep 2
    done
}

# 在后台启动监控
monitor_cpu &
monitor_pid=$!

# 运行主测试程序
timeout 10s ../test_busywait_optimized 2>&1 | tee busywait_test_result.log

# 停止监控
kill $monitor_pid 2>/dev/null || true

echo ""
echo "==================== 测试完成 ===================="

# 分析结果
if [ -f "busywait_test_result.log" ]; then
    echo "测试结果分析:"
    
    # 检查优化功能是否执行
    if grep -q "开始优化中断分布" busywait_test_result.log; then
        echo "✓ 中断优化功能已执行"
        opt_count=$(grep "共优化了" busywait_test_result.log | awk '{print $2}')
        if [ ! -z "$opt_count" ]; then
            echo "  优化的中断数量: $opt_count"
        fi
    else
        echo "⚠ 中断优化功能未执行（可能需要root权限）"
    fi
    
    # 检查定时器统计
    if grep -q "BusyWait stats" busywait_test_result.log; then
        echo ""
        echo "定时器性能统计:"
        grep "BusyWait stats" busywait_test_result.log | tail -3 | while read line; do
            echo "  $line"
        done
        
        # 提取最后的抖动值
        last_jitter=$(grep "BusyWait stats" busywait_test_result.log | tail -1 | grep -o "Jitter: [0-9]* ns" | awk '{print $2}')
        if [ ! -z "$last_jitter" ]; then
            if [ "$last_jitter" -lt 1000 ]; then
                echo "✓ 抖动性能优秀: ${last_jitter}ns"
            elif [ "$last_jitter" -lt 5000 ]; then
                echo "✓ 抖动性能良好: ${last_jitter}ns"
            else
                echo "⚠ 抖动较大: ${last_jitter}ns"
            fi
        fi
    else
        echo "⚠ 未找到性能统计数据"
    fi
    
    # 检查漂移校正
    if grep -q "Timer drift correction" busywait_test_result.log; then
        echo ""
        echo "检测到时钟漂移校正:"
        grep "Timer drift correction" busywait_test_result.log | tail -3
    fi
    
else
    echo "❌ 未找到测试结果文件"
fi

echo ""
echo "==================== 测试后系统状态 ===================="

# 显示CPU10的当前状态
if [ -f "/sys/devices/system/cpu/cpu10/cpufreq/scaling_governor" ]; then
    echo "CPU10调度策略: $(cat /sys/devices/system/cpu/cpu10/cpufreq/scaling_governor)"
fi

# 显示irqbalance状态
if systemctl is-active --quiet irqbalance 2>/dev/null; then
    echo "irqbalance服务: 运行中"
elif service irqbalance status >/dev/null 2>&1; then
    echo "irqbalance服务: 运行中"
else
    echo "irqbalance服务: 未运行"
fi

echo ""
echo "==================== 优化建议 ===================="
echo "1. 以root权限运行以启用完整优化: sudo $0"
echo "2. 确保CPU10专门用于实时任务"
echo "3. 监控系统负载，避免其他高负载任务干扰"
echo "4. 考虑在BIOS中禁用CPU频率调节"
echo "5. 如果需要更低抖动，考虑使用RT内核"

echo ""
echo "详细结果已保存到: busywait_test_result.log"
