# mini-stream-lab

流式解析组件，缺陷在任意切分下暴露。

```
make run
```

## 行计数（linefeed）验收

`src/linefeed.c` 的 `lf_next` 原先找换行不判边界，末行没有换行时会冲出缓冲
（ASan 报 global-buffer-overflow），且切分口径漏掉末尾残行。现在扫描严格限制
在缓冲长度内，末尾无换行的最后一段照常作为一行返回；空输入为 0 行，只有一个
`\n` 时为 1 行（一个空行）。

另外新增 `lf_stream_t`（`include/linefeed.h`）：字节按任意大小切块到达时维护
跨块残行，一行被切在两个块里只产出一次，计数口径与 `lf_next` 完全一致。

题面那份 5600 字节、七页各 800 字节的上报输入，七页行数固定复现为
`199 199 200 199 200 199 198`（合计 1394）；朴素的“每页只数换行”模型得到
`... 199 197`、总计 1393，第七页恰好少一行，与采样症状对应。

五条标准由 `tests/test_linefeed.c` 逐条断言（失败返回非零）：

1. 七页切块以及块长 1..5600 全扫，流式行序列与整块 `lf_next` 逐个相等；
2. 末尾无换行时最后一行计入（含原始 `aa\nbb\ncc` 越界回归）；
3. 空输入行数为零；
4. 只有换行符时行数为一；
5. 5600 字节七个数逐一相等，总行数 1394，误差零行。

复现：

```
make clean && make all
./build/asan/test_linefeed            # 五条标记 [1/5]..[5/5] 与 OK 行，退出码 0
make run                              # 全部 20 个测试二进制，逐个打印 exit=0
```

仓库内留存的真实运行输出：`tests/test_linefeed.log`（本用例）、
`tests/full_suite.log`（20 个测试在 ASan+UBSan 下逐个运行的完整输出与退出码）。
默认 `MODE=asan` 带 AddressSanitizer/UndefinedBehaviorSanitizer；
`make MODE=normal all` 可做无消毒器构建。
