# 按键扩展改动记录（便于复原）

记录时间：2026-07-14  
基准提交：`3193f61`（`docs: add project README...`，按键功能加入前的 `main`）

## 改了哪些文件

| 文件 | 改动摘要 |
|------|----------|
| `Core/Src/main.c` | 新增 `[KEY]` 块：PA0 输入、消抖、`KEY_Scan()` 电平跟随控制 PB5（接地=H/吸合，悬空=L/释放）；保留翻转模式可选 |
| `Core/Src/stm32f1xx_hal_msp.c` | SWD 修复：`SWJ_DISABLE` → `SWJ_NOJTAG`，避免烧录后无法重连 |
| `SYNC_CTRL1.ioc` | 新增 `PA0`=KEY 输入上拉；调试改为 Serial Wire（去掉 No_Debug） |
| `README.md` | PA0 引脚、ioc 占用、SWD 说明、复原指引 |

**未改**：串口 `H`/`L`/`T` 回调逻辑、PB5 继电器驱动方式、时钟/USART 配置。

## 备份文件（加按键前的完整副本）

从 git `HEAD`（加按键前）导出，可直接覆盖复原：

| 备份 | 对应原文件 |
|------|------------|
| `Core/Src/main.c.pre_key.bak` | `Core/Src/main.c` |
| `SYNC_CTRL1.ioc.pre_key.bak` | `SYNC_CTRL1.ioc` |
| `README.md.pre_key.bak` | `README.md` |

## 复原方法（三选一）

### 方法 A：只关按键功能（最快，代码仍留着）

在 `main.c` 里把：

```c
#define KEY_FEATURE_ENABLE  1
```

改成：

```c
#define KEY_FEATURE_ENABLE  0
```

重新编译烧录 → 行为回到「仅串口控制」，主循环不再扫键，也不初始化 PA0。

### 方法 B：用备份文件整文件覆盖（彻底回到加按键前）

在工程根目录 PowerShell：

```powershell
Copy-Item -Force Core\Src\main.c.pre_key.bak Core\Src\main.c
Copy-Item -Force SYNC_CTRL1.ioc.pre_key.bak SYNC_CTRL1.ioc
Copy-Item -Force README.md.pre_key.bak README.md
```

然后在 CubeIDE 中重新 Build。

### 方法 C：用 git 还原（若尚未提交按键改动）

```powershell
git checkout HEAD -- Core/Src/main.c SYNC_CTRL1.ioc README.md
```

## main.c 内标记约定

- 所有新增代码包在 `========== [KEY] ... ==========` 之间  
- 被替换的**原逻辑**用 `/* [原代码] ... */` 或 `#if !KEY_FEATURE_ENABLE` 保留，**不删除**  
- 搜 `KEY_FEATURE_ENABLE` / `[KEY]` / `[原代码]` 即可定位

## 接线（按键启用时）

```
PA0 -- 按键 -- GND
```

内部上拉：悬空=高（释放/L），接地=低（吸合/H）。默认 `KEY_MODE_LEVEL=1` 电平跟随；`KEY_MODE_LEVEL=0` 为按一次翻转。
