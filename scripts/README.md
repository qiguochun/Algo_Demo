# Scripts 文件夹

此文件夹包含所有与项目相关的Shell脚本和配置文件。

## 文件说明

### Shell脚本
- `test_performance.sh` - 性能测试脚本，测试不同定时器方案的性能
- `test_busywait_optimization.sh` - BusyWait定时器优化测试脚本
- `realtime_tools.sh` - 实时系统工具和配置脚本
- `disable_interrupts.sh` - 中断禁用脚本

### 配置文件
- `default_script.txt` - 默认脚本配置
- `kernel_boot_params.txt` - 内核启动参数配置
- `INTERRUPT_OPTIMIZATION_GUIDE.md` - 中断优化指南

## 使用说明

所有脚本都需要从项目根目录运行，或者使用相对路径：

```bash
# 从项目根目录运行
cd /home/djh/work/AlgoFw_Proj/Algo_Demo
./scripts/test_performance.sh

# 从scripts目录运行
cd scripts
./test_performance.sh
```

## 注意事项

- 某些脚本需要root权限运行
- 测试脚本会自动编译所需的可执行文件
- 日志文件会生成在脚本运行的目录中
