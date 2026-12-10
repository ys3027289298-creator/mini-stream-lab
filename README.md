# mini-stream-lab

流式解析组件，缺陷在任意切分下暴露。

```
make run
```

`make run` 会用 ASan + UBSan 编译并运行 `tests/` 下全部模块测试，
每个测试以退出码表示成败（0 全部通过）。

## 帧接收五条验收

帧格式：每帧 = 4 字节小端长度头 + 负载（见 `src/framesplit.c`）。
`tests/test_receiver.c` 把题面五条标准做成了断言式端到端核对，
并额外用 socketpair 模拟“从服务端连接上收帧”：

```
make build/asan/test_receiver
./build/asan/test_receiver        # 末尾打印 receiver: OK — all five criteria hold
```

五条与核对位置一一对应：

1. 长度头写 200、实际只剩 4 字节的截断帧，拒收次数为 1、被收下次数为 0
   （`[1/5]`，块长 1/64/100/1000 各跑一遍；`fs_next` 原语层同样返回 -1）。
2. 切块喂出的帧与 `fs_next` 在整块缓冲上切出的帧逐帧、逐字节相等
   （`[2/5]`，块长 1/3/16/64/100/257/1000/4096）。
3. 已收下的帧逐行写入只增台账（模拟数据库）并落盘做读回对账；
   后续截断帧被拒后台账行数与内容不变，不发生回退（`[3/5]`，块长 100）。
4. 长度头为 0 的帧在接收循环里跳过，相邻与首尾的零头都不影响后续帧
   （`[4/5]`，构造 4 个零长度头，只交付 `AAA`、`hello` 两帧）。
5. 切块长度从 16 到 4000 每一维档全扫（3985 档），每档都是 72 帧、
   与整块结果两两相等（`[5/5]`）。

流式接收器 API 为 `fs_rx_init / fs_rx_feed / fs_rx_eof / fs_rx_next /
fs_rx_free`：任意大小的到达块都可以反复 `fs_rx_feed`，完整帧由
`fs_rx_next` 取出；未凑齐时返回 0 等待更多字节，EOF 仍残的帧计入
`rx->truncated` 并置 `rx->dead`，永远不会作为完整帧交付。

不带 sanitizer 的普通构建：`make MODE=release run`。
