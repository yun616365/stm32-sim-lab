# Contributing

感谢关注。这个项目优先保证**可复现**和**可测试**，提交前请确认：

## 本地检查

```bash
./build.sh                 # Windows / Git Bash
```

或：

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

要求：

- 所有测试通过；
- 不引入新的编译警告；
- 核心代码保持无动态内存、无厂商头文件；
- 新增行为配对应的单元测试。

## 提交信息

建议使用 Conventional Commits 风格：

```text
feat: add virtual temperature sensor
fix: handle FIFO overflow pointer wraparound
test: cover 240 bpm refractory boundary
docs: explain STM32 porting steps
```

## 代码风格

- C11，4 空格缩进；
- 函数级注释说明"做什么"和"为什么"，而不是逐行翻译；
- 公开头文件放在 `core/include/core/`；
- 平台相关代码只放在 `platform/<name>/`。

## 数据与隐私

不要提交真实的个人生理数据。回放数据请先匿名化，或在仓库中只保留合成/公开数据集样本，并注明来源与许可。
