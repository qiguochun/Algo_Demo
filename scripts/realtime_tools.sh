#!/bin/bash

# 实时性能监控和优化工具

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

show_help() {
    echo "实时性能监控和优化工具"
    echo ""
    echo "用法: $0 [选项]"
    echo ""
    echo "选项:"
    echo "  -m, --monitor           监控当前中断分布"
    echo "  -o, --optimize          优化中断分布"
    echo "  -s, --status            显示系统实时性状态"
    echo "  -c, --config            生成内核启动参数配置"
    echo "  -t, --test              运行实时性能测试"
    echo "  -h, --help              显示此帮助信息"
    echo ""
    echo "示例:"
    echo "  $0 -m                   # 监控中断"
    echo "  sudo $0 -o             # 优化中断分布"
    echo "  $0 -s                   # 查看状态"
}

monitor_interrupts() {
    echo "实时中断监控 (按 Ctrl+C 退出)"
    echo "=================================="
    
    while true; do
        clear
        echo "时间: $(date)"
        echo ""
        
        # 显示每个CPU的中断计数
        echo "各CPU中断统计:"
        echo "CPU    中断总数    增长率"
        
        for cpu in 0 9 10 11; do
            if [ -f "/sys/devices/system/cpu/cpu$cpu/online" ]; then
                # 计算该CPU的总中断数
                total=$(awk -v cpu=$((cpu+2)) 'NR>1 && NF>cpu {sum+=$cpu} END{print sum+0}' /proc/interrupts)
                echo "CPU$cpu   $total"
            fi
        done
        
        echo ""
        echo "专用CPU核心状态:"
        
        # 检查CPU9,10,11的任务数量
        for cpu in 9 10 11; do
            if [ -d "/sys/devices/system/cpu/cpu$cpu" ]; then
                # 获取运行在该CPU上的任务数
                tasks=$(ps -eo psr,comm | grep "^[[:space:]]*$cpu" | wc -l)
                echo "CPU$cpu: $tasks 个任务在运行"
                
                # 显示主要任务
                if [ $tasks -gt 0 ]; then
                    echo "      主要任务:"
                    ps -eo psr,comm,pid,rtprio | grep "^[[:space:]]*$cpu" | head -3 | \
                    while read psr comm pid rtprio; do
                        echo "        $comm (PID:$pid, RT:$rtprio)"
                    done
                fi
            fi
        done
        
        echo ""
        echo "最活跃的中断源 (top 10):"
        awk 'NR>1 {
            total = 0
            for(i=2; i<=NF-1; i++) total += $i
            name = $NF
            printf "%10d  %s\n", total, name
        }' /proc/interrupts | sort -nr | head -10
        
        sleep 2
    done
}

optimize_system() {
    if [[ $EUID -ne 0 ]]; then
        echo "错误: 需要root权限来优化系统设置"
        echo "请使用: sudo $0 -o"
        exit 1
    fi
    
    echo "正在优化系统实时性能..."
    
    # 运行中断优化脚本
    if [ -f "$SCRIPT_DIR/disable_interrupts.sh" ]; then
        bash "$SCRIPT_DIR/disable_interrupts.sh"
    else
        echo "警告: 中断优化脚本不存在"
    fi
    
    # 设置CPU调度器
    echo "设置CPU调度策略..."
    for cpu in 0; do
        echo "performance" > /sys/devices/system/cpu/cpu$cpu/cpufreq/scaling_governor 2>/dev/null || true
    done
    
    # 禁用不必要的内核服务
    echo "优化内核服务..."
    echo 0 > /proc/sys/kernel/nmi_watchdog 2>/dev/null || true
    
    # 设置VM参数
    echo "优化虚拟内存参数..."
    echo 1 > /proc/sys/vm/swappiness 2>/dev/null || true
    
    echo "系统优化完成！"
}

show_status() {
    echo "==================== 系统实时性状态 ===================="
    
    # CPU信息
    echo "CPU配置:"
    echo "  总CPU数: $(nproc)"
    echo "  在线CPU: $(cat /sys/devices/system/cpu/online)"
    
    # 隔离CPU检查
    if [ -f "/sys/devices/system/cpu/isolated" ]; then
        isolated=$(cat /sys/devices/system/cpu/isolated)
        if [ -n "$isolated" ]; then
            echo "  隔离CPU: $isolated"
        else
            echo "  隔离CPU: 无"
        fi
    fi
    
    # 调度策略
    echo ""
    echo "当前进程调度信息:"
    echo "  PID: $$"
    echo "  调度策略: $(chrt -p $$ 2>/dev/null | grep 'scheduling policy' || echo '未知')"
    
    # 中断统计
    echo ""
    echo "中断分布统计:"
    for cpu in 0 9 10 11; do
        if [ -f "/proc/cpuinfo" ]; then
            total=$(awk -v cpu=$((cpu+2)) 'NR>1 && NF>cpu {sum+=$cpu} END{print sum+0}' /proc/interrupts)
            echo "  CPU$cpu: $total 个中断"
        fi
    done
    
    # 内存锁定状态
    echo ""
    echo "内存状态:"
    if [ -f "/proc/meminfo" ]; then
        locked=$(grep "Mlocked:" /proc/meminfo | awk '{print $2}')
        echo "  锁定内存: ${locked:-0} kB"
    fi
    
    # 实时进程
    echo ""
    echo "实时进程 (top 5):"
    ps -eo pid,rtprio,comm,psr | grep -v " -" | head -6
    
    # 系统负载
    echo ""
    echo "系统负载:"
    uptime
}

generate_kernel_config() {
    echo "==================== 内核启动参数配置 ===================="
    echo "将以下参数添加到 /etc/default/grub 的 GRUB_CMDLINE_LINUX 中:"
    echo ""
    
    cat << 'EOF'
# 完整的实时优化启动参数
GRUB_CMDLINE_LINUX="isolcpus=9,10,11 nohz_full=9,10,11 rcu_nocbs=9,10,11 irqaffinity=0 intel_pstate=disable transparent_hugepage=never numa_balancing=disable intel_idle.max_cstate=0 processor.max_cstate=0"
EOF
    
    echo ""
    echo "应用步骤:"
    echo "1. sudo nano /etc/default/grub"
    echo "2. 修改 GRUB_CMDLINE_LINUX 行"
    echo "3. sudo update-grub"
    echo "4. 重启系统"
    
    echo ""
    echo "验证步骤:"
    echo "cat /proc/cmdline  # 检查启动参数"
    echo "cat /sys/devices/system/cpu/isolated  # 检查CPU隔离"
}

run_performance_test() {
    echo "==================== 实时性能测试 ===================="
    
    # 编译测试程序
    if [ -f "$SCRIPT_DIR/platform_10k_timerfd.c" ]; then
        echo "编译TimerFD测试程序..."
        gcc -o /tmp/timerfd_test \
            "$SCRIPT_DIR/main.c" \
            "$SCRIPT_DIR/platform_10k_timerfd.c" \
            -lm -lpthread -lrt -DDEBUG_TIMER_JITTER
        
        if [ $? -eq 0 ]; then
            echo "运行10秒性能测试..."
            timeout 10s /tmp/timerfd_test 2>&1 | tee /tmp/performance_test.log
            
            echo ""
            echo "测试结果摘要:"
            grep -E "(stats|Jitter|Missed)" /tmp/performance_test.log | tail -5
        else
            echo "编译失败"
            return 1
        fi
    else
        echo "测试程序源码不存在"
        return 1
    fi
}

# 主程序
case "$1" in
    -m|--monitor)
        monitor_interrupts
        ;;
    -o|--optimize)
        optimize_system
        ;;
    -s|--status)
        show_status
        ;;
    -c|--config)
        generate_kernel_config
        ;;
    -t|--test)
        run_performance_test
        ;;
    -h|--help|*)
        show_help
        ;;
esac
