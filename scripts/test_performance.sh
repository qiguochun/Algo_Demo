#!/bin/bash

# 高精度定时器性能测试脚本

echo "==================== 高精度定时器性能对比测试 ===================="
echo "本脚本将测试三种不同的10kHz定时器实现方案"
echo ""

# 检查是否有root权限
if [[ $EUID -ne 0 ]]; then
   echo "警告: 建议以root权限运行以获得最佳实时性能"
   echo "sudo $0"
   echo ""
fi

# 编译所有方案
echo "正在编译测试程序..."
cd /home/djh/work/AlgoFw_Proj/Algo_Demo

# 编译方案1：信号定时器
echo "编译方案1: 信号定时器"
gcc -o test_signal_timer main.c platform/platform_10k.c -lm -lpthread -lrt -DDEBUG_TIMER_JITTER

# 编译方案2：TimerFD
echo "编译方案2: TimerFD定时器"
gcc -o test_timerfd_timer main.c platform/platform_10k_timerfd.c -lm -lpthread -lrt -DDEBUG_TIMER_JITTER

# 编译方案3：BusyWait
echo "编译方案3: BusyWait定时器"
gcc -o test_busywait_timer main.c platform/platform_10k_busywait.c -lm -lpthread -lrt -DDEBUG_TIMER_JITTER

echo "编译完成！"
echo ""

# 系统信息
echo "==================== 系统信息 ===================="
echo "CPU信息:"
lscpu | grep -E "(Model name|CPU\(s\)|Thread|Core)"
echo ""
echo "内核版本:"
uname -r
echo ""
echo "当前CPU调度策略和优先级:"
chrt -p $$
echo ""

# 性能建议
echo "==================== 性能优化建议 ===================="
echo "1. 以root权限运行: sudo ./test_performance.sh"
echo "2. 禁用CPU频率调节: sudo cpupower frequency-set -g performance"
echo "3. 隔离CPU核心: 在grub中添加 isolcpus=1,2,3"
echo "4. 禁用不必要的服务和中断"
echo "5. 使用实时内核: linux-rt"
echo ""

echo "==================== 测试选项 ===================="
echo "选择要测试的定时器方案:"
echo "1) 信号定时器 (POSIX timer + signals)"
echo "2) TimerFD定时器 (timerfd + epoll) [推荐]"
echo "3) 忙等待定时器 (busy wait) [最低抖动，高CPU占用]"
echo "4) 全部测试"
echo ""
read -p "请输入选择 (1-4): " choice

run_test() {
    local name=$1
    local executable=$2
    local duration=10
    
    echo ""
    echo "==================== 测试 $name ===================="
    echo "测试时长: ${duration}秒"
    echo "开始测试..."
    
    # 设置CPU性能模式
    if command -v cpupower &> /dev/null; then
        sudo cpupower frequency-set -g performance 2>/dev/null || true
    fi
    
    # 运行测试
    timeout ${duration}s ../$executable 2>&1 | tee ${name}_test_result.log
    
    echo ""
    echo "$name 测试完成，结果已保存到 ${name}_test_result.log"
    
    # 分析结果
    if grep -q "stats" ${name}_test_result.log; then
        echo "抖动统计摘要:"
        grep -E "(stats|Jitter)" ${name}_test_result.log | tail -5
    fi
    
    sleep 2
}

case $choice in
    1)
        run_test "Signal_Timer" "test_signal_timer"
        ;;
    2)
        run_test "TimerFD_Timer" "test_timerfd_timer"
        ;;
    3)
        run_test "BusyWait_Timer" "test_busywait_timer"
        ;;
    4)
        echo "开始全面测试..."
        run_test "Signal_Timer" "test_signal_timer"
        run_test "TimerFD_Timer" "test_timerfd_timer"
        run_test "BusyWait_Timer" "test_busywait_timer"
        
        echo ""
        echo "==================== 测试总结 ===================="
        echo "所有测试完成！请查看各个日志文件进行对比:"
        ls -la *_test_result.log
        ;;
    *)
        echo "无效选择"
        exit 1
        ;;
esac

echo ""
echo "==================== 结果分析建议 ===================="
echo "1. 关注Jitter值（抖动），越小越好"
echo "2. 关注Missed events（遗漏事件），应该为0"
echo "3. TimerFD方案通常有最好的性能/资源平衡"
echo "4. 忙等待方案抖动最小但CPU占用最高"
echo "5. 如果仍有抖动问题，考虑使用RT内核"
