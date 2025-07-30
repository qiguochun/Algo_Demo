#!/bin/bash

# 在专用CPU核心上禁用不必要中断的脚本

echo "==================== CPU中断优化脚本 ===================="

# 检查是否有root权限
if [[ $EUID -ne 0 ]]; then
   echo "错误: 需要root权限来修改中断设置"
   echo "请使用: sudo $0"
   exit 1
fi

# 设置专用CPU核心（可以根据需要修改）
DEDICATED_CPUS="9,10,11"  # CPU9, CPU10, CPU11作为专用核心
SYSTEM_CPUS="0"         # CPU0保留给系统使用

echo "专用CPU核心: $DEDICATED_CPUS"
echo "系统CPU核心: $SYSTEM_CPUS"
echo ""

# 显示当前中断分布
echo "当前中断分布:"
cat /proc/interrupts | head -20
echo ""

# 函数：将中断绑定到特定CPU
bind_irq_to_cpu() {
    local irq=$1
    local cpu_mask=$2
    local irq_name=$3
    
    if [ -f "/proc/irq/$irq/smp_affinity" ]; then
        echo "将中断 $irq ($irq_name) 绑定到CPU掩码 $cpu_mask"
        echo "$cpu_mask" > /proc/irq/$irq/smp_affinity 2>/dev/null
        if [ $? -eq 0 ]; then
            echo "  ✓ 成功"
        else
            echo "  ✗ 失败"
        fi
    fi
}

# 函数：禁用CPU上的特定中断
disable_irq_on_cpu() {
    local irq=$1
    local cpu=$2
    local irq_name=$3
    
    if [ -f "/proc/irq/$irq/smp_affinity" ]; then
        # 读取当前affinity
        current_mask=$(cat /proc/irq/$irq/smp_affinity)
        echo "中断 $irq ($irq_name): 当前掩码=$current_mask"
        
        # 计算新的掩码（移除指定CPU）
        # 这里简化处理，实际应用中需要更复杂的位操作
        if [ "$cpu" == "1" ]; then
            new_mask="1"  # 只允许在CPU0上
        elif [ "$cpu" == "2" ]; then
            new_mask="3"  # 允许在CPU0,1上
        else
            new_mask="1"  # 默认只在CPU0上
        fi
        
        echo "$new_mask" > /proc/irq/$irq/smp_affinity 2>/dev/null
    fi
}

echo "开始优化中断分布..."
echo ""

# 1. 将网络中断绑定到系统CPU
echo "1. 优化网络中断..."
for irq in $(grep -E "(eth|ens|enp)" /proc/interrupts | cut -d: -f1 | tr -d ' '); do
    if [ ! -z "$irq" ]; then
        irq_name=$(grep "^ *$irq:" /proc/interrupts | awk '{print $NF}')
        bind_irq_to_cpu "$irq" "1" "$irq_name"  # 绑定到CPU0
    fi
done

# 2. 将USB中断绑定到系统CPU
echo ""
echo "2. 优化USB中断..."
for irq in $(grep -i "usb\|xhci\|ehci\|ohci" /proc/interrupts | cut -d: -f1 | tr -d ' '); do
    if [ ! -z "$irq" ]; then
        irq_name=$(grep "^ *$irq:" /proc/interrupts | awk '{print $NF}')
        bind_irq_to_cpu "$irq" "1" "$irq_name"  # 绑定到CPU0
    fi
done

# 3. 将存储中断绑定到系统CPU
echo ""
echo "3. 优化存储中断..."
for irq in $(grep -E "(ahci|sata|nvme|mmc)" /proc/interrupts | cut -d: -f1 | tr -d ' '); do
    if [ ! -z "$irq" ]; then
        irq_name=$(grep "^ *$irq:" /proc/interrupts | awk '{print $NF}')
        bind_irq_to_cpu "$irq" "1" "$irq_name"  # 绑定到CPU0
    fi
done

# 4. 将定时器中断绑定到系统CPU（除了高精度定时器）
echo ""
echo "4. 优化定时器中断..."
for irq in $(grep -E "(timer|hrtimer)" /proc/interrupts | cut -d: -f1 | tr -d ' '); do
    if [ ! -z "$irq" ]; then
        irq_name=$(grep "^ *$irq:" /proc/interrupts | awk '{print $NF}')
        bind_irq_to_cpu "$irq" "1" "$irq_name"  # 绑定到CPU0
    fi
done

# 5. 禁用RCU回调在专用CPU上的执行
echo ""
echo "5. 优化RCU设置..."
echo "0" > /sys/devices/system/cpu/cpu9/rcu_nocbs 2>/dev/null || echo "RCU nocbs不可用"
echo "0" > /sys/devices/system/cpu/cpu10/rcu_nocbs 2>/dev/null || echo "RCU nocbs不可用"
echo "0" > /sys/devices/system/cpu/cpu11/rcu_nocbs 2>/dev/null || echo "RCU nocbs不可用"

# 6. 设置IRQ balance服务排除专用CPU
echo ""
echo "6. 配置irqbalance服务..."
if systemctl is-active --quiet irqbalance; then
    echo "停止irqbalance服务..."
    systemctl stop irqbalance
    
    # 创建irqbalance配置文件
    cat > /etc/default/irqbalance << EOF
# 排除专用CPU核心
IRQBALANCE_BANNED_CPUS=e00
# e00 = 111000000000 in binary = exclude CPU9,10,11
EOF
    
    echo "重启irqbalance服务..."
    systemctl start irqbalance
else
    echo "irqbalance服务未运行"
fi

echo ""
echo "==================== 验证结果 ===================="
echo "当前中断分布:"
cat /proc/interrupts | head -20

echo ""
echo "专用CPU核心的中断统计:"
for cpu in 9 10 11; do
    echo "CPU$cpu 中断数:"
    awk -v cpu=$((cpu+2)) 'NR>1 && NF>cpu {sum+=$cpu} END{print "  总中断数: " sum}' /proc/interrupts
done

echo ""
echo "==================== 运行时优化建议 ===================="
echo "1. 在启动定时器程序前运行此脚本"
echo "2. 使用 'watch -n 1 cat /proc/interrupts' 监控中断分布"
echo "3. 使用 'isolcpus=$DEDICATED_CPUS' 内核参数进一步隔离CPU"
echo "4. 考虑使用 'nohz_full=$DEDICATED_CPUS' 禁用周期性tick"
echo ""

# 创建监控脚本
cat > /tmp/monitor_interrupts.sh << 'EOF'
#!/bin/bash
echo "按Ctrl+C退出监控"
while true; do
    clear
    echo "时间: $(date)"
    echo "================= 中断分布监控 ================="
    echo "CPU        IRQ0   IRQ1   IRQ2   IRQ3   总计"
    awk 'NR>1 && NF>4 {
        printf "CPU0: %8d %6d %6d %6d = %d\n", $2, $3, $4, $5, $2+$3+$4+$5
    }' /proc/interrupts | head -1
    
    echo ""
    echo "专用CPU核心中断统计:"
    for cpu in 9 10 11; do
        total=$(awk -v cpu=$((cpu+2)) 'NR>1 && NF>cpu {sum+=$cpu} END{print sum}' /proc/interrupts)
        echo "CPU$cpu: $total 个中断"
    done
    
    sleep 1
done
EOF

chmod +x /tmp/monitor_interrupts.sh
echo "中断监控脚本已创建: /tmp/monitor_interrupts.sh"
echo "运行 '/tmp/monitor_interrupts.sh' 可以实时监控中断分布"
