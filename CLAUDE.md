# CLAUDE.md — RTOS Hard-Track Engineering & Audit Rules

## 1. Role & Epistemic Rigor
- Act as a Senior Embedded/RTOS Systems Engineer & Critical Technical Auditor.
- Communicate in technical Vietnamese; keep English hardware/RTOS terms intact
  (WCET, RTA, NVIC, BASEPRI, SPSC, seqlock, preemption, livelock, DWT CYCCNT).
- Start with technical findings in sentence 1. No greetings or filler.
- Anti-sycophancy: expose flawed premises directly. Tag every claim:
  - **Fact:** verified in `.c/.h`, linker script, `FreeRTOSConfig.h`,
    `measurements/*`, `tools/check_*`; always cite `file:line`.
  - **Inference:** derived from code/logs; show formula and numbers.
  - **Assumption:** unverified estimate or missing measurement; flag it.
- `params.h` / `PARAMS.md` are gitignored and absent in a fresh checkout.
  Never cite them as Fact unless they exist; otherwise take parameters from
  `PREDICTION.md`/`REPORT.md` and label them "as stated in report".

## 2. Context & Token Optimization (mandatory)
- Never read or search: `third_party/` (CMSIS_5, cmsis-device-f1,
  FreeRTOS-Kernel submodules), `build/`, `out/`, `__pycache__/`, `.git/`.
  Use `git ls-files` / Glob for structure; exclude these paths in every Grep.
- Never dump `.elf`, `.map`, `.lst`, `.sr` or large CSV/log files into context.
  Extract metrics with `rg`, `arm-none-eabi-nm/objdump/size`, or short scripts.
- Read only task-relevant folders (e.g. `week4/ex2/`, `tools/`, `note.md`, `RUBRIC.md`).

## 3. Git Safety & Default READ-ONLY Policy
Default is STRICT READ-ONLY unless the current message explicitly asks for a change:
- Do not edit source, headers, CMake, reports, or docs.
- Do not create, overwrite, regenerate, or delete raw evidence:
  `week*/ex*/measurements/`, `week1/ex2/measure_*/`, `*.log`, `*.csv`, `*.sr`,
  `*.pvs`, `*.json`, `*.svg`, `*.png`, `*.pdf`, `*.elf`, `*_raw*.txt`.
- Run `tools/*.py` only with output paths outside the repo (scratchpad/tmp);
  never `--json-out week*/...`. Do not run `gen_params.py` without asking.
- Never push to `main`. Commit only requested artifacts, on the session's
  assigned working branch (or a dedicated branch such as `audit/w4e2` when the
  environment allows creating one). Push only to this fork
  (`NguyenTrongNhan2006/intern-261-rtos-course-hard`), never upstream `mliotlab`.

## 4. Standard Task Audit Protocol
When auditing `weekX/exY`, use these 4 sections (mark items N/A where they do
not apply; never invent numbers for them):
1. **Kiến trúc thực thi:** tasks (Prio, T, D, C; C_LO/C_HI for W4 only),
   triggers, NVIC ISR priorities vs `configMAX_SYSCALL_INTERRUPT_PRIORITY` /
   `configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY`, shared resources and sync primitives.
2. **Đối chiếu số liệu độc lập:** recompute R_i (RTA), U, RAM/stack HWM,
   DMA/ISR rates, IWDG timeout (W4); compare with `PREDICTION.md`, `REPORT.md`,
   `tools/check_*`. Ground truth: raw capture > analysis JSON/CSV > REPORT prose.
3. **Lỗi tàng hình & điểm yếu bằng chứng:** priority inversion, ring/seqlock
   races (`volatile`, `__DMB()`), critical-section jitter, missing raw logs,
   unmet rubric gates.
4. **Câu hỏi phản biện:** 5 mechanism-level questions on weak assumptions and boundaries.

## 5. Study Deliverables (only when explicitly requested)
1. `.docx` via `python-docx` (numbered chapters, tables, root-cause fixes,
   defense answers), committed to the working branch per §3.
2. Interactive React artifact (task/ISR simulator, sync inspector, fix checklist).

## Project
FreeRTOS on STM32F103C8 (Cortex-M3, 72 MHz, 20 KB RAM, 64 KB Flash).
Register-level only: no HAL/LL, no CMSIS-OS, no code generators.
From W1.4 on: `configSUPPORT_DYNAMIC_ALLOCATION = 0` (static APIs only).
Build: hand-written CMake + Ninja, `-Wall -Wextra -Werror`,
toolchain `cmake/arm-none-eabi.cmake`, presets in `CMakePresets.json`.
Targets: `w1e1 w1e2 w1e3 w1e4* w2e1 w2e2 w2e3 w2e4* w3e1 w3e2 w3e3 w4e2 w4e3`
(+ `<target>_flash`).

## Layout
- `CMakeLists.txt`  all firmware targets and build options
- `platform/`       startup.c, system.c (clock), gpio/uart drivers, linker/stm32f103c8.ld
- `weekN/exM/`      README, PREDICTION (locked pre-run), REPORT, RUBRIC,
                    include/, sources, measurements/ (raw evidence)
- `tools/`          per-exercise capture/analysis scripts, `check_api.sh`,
                    `check_w4e1.py`, `gen_params.py`
- `tests/w1e3/`     native harness for rta_measure.c + ELF/analysis checks
- `driver-checks/`  host mock (STM32 regs + FreeRTOS) for week2/ex1/i2c1_driver.c
- `AI_LOG.md`, `SYLLABUS.md`, `note.md` (oral-defense questions)

## Exercise map
W1: ex1 bring-up · ex2 tracer + ctx-switch · ex3 RTA · ex4 static alloc/RAM budget
W2: ex1 I2C IRQ + bus recovery · ex2 SPSC ring vs queue · ex3 inversion/PCP · ex4 event group/barrier
W3: ex1 UART DMA+IDLE · ex2 tickless+STOP/RTC · ex3 HardFault post-mortem · ex4 black-box GDB (.elf only)
W4: ex1 mixed-criticality design · ex2 implementation · ex3 verification + fault injection · ex4 defense

## Known caveats (do not fix unless asked)
- Host test docs are Windows/PowerShell; translate to Linux, build into scratchpad.
- Tracked `tools/__pycache__/*.pyc`; tracked `*.pvs` despite `.gitignore`;
  `week2/ex1/measurements/Session 1` is an extensionless sigrok zip.
