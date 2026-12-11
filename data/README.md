# data/

Generated capture files are intentionally ignored by Git.

Run the simulator to create one:

```bash
./build/sim > data/demo_ppg.csv
```

Columns:

| column | meaning |
|---|---|
| `t_ms` | simulated time in milliseconds |
| `raw_red` | raw 18-bit red channel |
| `raw_ir` | raw 18-bit IR channel |
| `filtered` | output of the 0.5-4 Hz PPG filter |
| `bpm` | current heart-rate estimate |
| `quality` | 0..1 signal-quality estimate |

The sample in `docs/demo.png` and `docs/demo.gif` was produced from this
synthetic signal.
