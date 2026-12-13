#!/usr/bin/env python3
"""桌面演示工具：点按钮跑自检、看报警、生成对比图。

用法：
    双击项目根目录的 demo_gui.bat，或者：
    python tools/demo_gui.py
"""

from __future__ import annotations

import argparse
import os
import subprocess
import sys
import threading
import tkinter as tk
from tkinter import filedialog, messagebox, simpledialog, ttk

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TOOLS = os.path.join(ROOT, "tools")
RAW_DIR = os.path.join(
    ROOT, "data", "mendeley",
    "A dataset of simultaneous collected ECG and PPG signals", "Raw_data")
DEMO_HR = os.path.join(ROOT, "examples", "hr_demo.csv")
PPG_SAMPLE = os.path.join(ROOT, "data", "mendeley", "001_1_ppg.csv")
PY = sys.executable


def find_sim() -> str:
    for name in ("sim", "sim.exe"):
        path = os.path.join(ROOT, "build", name)
        if os.path.exists(path):
            return path
    return os.path.join(ROOT, "build", "sim")


def list_records() -> list[str]:
    if not os.path.isdir(RAW_DIR):
        return []
    return sorted(name[:-4] for name in os.listdir(RAW_DIR)
                  if name.endswith(".csv"))


def open_path(path: str) -> None:
    if os.name == "nt":
        os.startfile(path)  # noqa: S606
    elif sys.platform == "darwin":
        subprocess.run(["open", path], check=False)
    else:
        subprocess.run(["xdg-open", path], check=False)


class DemoApp:
    def __init__(self, root: tk.Tk) -> None:
        self.root = root
        self.root.title("心率仿真演示工具")
        self.root.geometry("780x580")
        try:
            # 字体名带空格，必须用花括号包起来，否则 Tk 会把 YaHei 当成字号。
            root.option_add("*Font", "{Microsoft YaHei} 10")
        except tk.TclError:
            pass

        self.status = tk.StringVar(value="就绪")
        self.record = tk.StringVar(value="")

        ttk.Label(root, text="心率仿真、回放与预警平台",
                  font=("Microsoft YaHei", 15, "bold")).pack(
            anchor="w", padx=12, pady=(12, 2))
        ttk.Label(root, text="点按钮运行，结果显示在下面。").pack(
            anchor="w", padx=12)

        buttons = ttk.Frame(root)
        buttons.pack(fill="x", padx=12, pady=8)
        ttk.Button(buttons, text="① 一键自检",
                   command=self.run_quick_test).grid(row=0, column=0,
                                                     padx=4, pady=4)
        ttk.Button(buttons, text="② 报警演示",
                   command=self.run_alerts).grid(row=0, column=1,
                                                 padx=4, pady=4)
        ttk.Button(buttons, text="③ 真实 PPG 回放",
                   command=self.run_replay).grid(row=0, column=2,
                                                 padx=4, pady=4)
        ttk.Button(buttons, text="④ 导入心率 CSV",
                   command=self.import_hr).grid(row=0, column=3,
                                                padx=4, pady=4)
        ttk.Button(buttons, text="⑤ 导入 PPG 波形",
                   command=self.import_ppg).grid(row=0, column=4,
                                                 padx=4, pady=4)

        row = ttk.Frame(root)
        row.pack(fill="x", padx=12, pady=2)
        ttk.Label(row, text="记录：").pack(side="left")
        self.combo = ttk.Combobox(row, textvariable=self.record,
                                  width=12, state="readonly")
        self.combo.pack(side="left", padx=4)
        ttk.Button(row, text="生成对比图并打开",
                   command=self.run_plot).pack(side="left", padx=4)
        ttk.Button(row, text="打开 README 图",
                   command=self.open_readme_plot).pack(side="left", padx=4)

        ttk.Label(root, textvariable=self.status,
                  foreground="#666").pack(anchor="w", padx=12, pady=(4, 0))

        frame = ttk.Frame(root)
        frame.pack(fill="both", expand=True, padx=12, pady=8)
        self.text = tk.Text(frame, wrap="word", height=20)
        scroll = ttk.Scrollbar(frame, command=self.text.yview)
        self.text.configure(yscrollcommand=scroll.set)
        self.text.pack(side="left", fill="both", expand=True)
        scroll.pack(side="right", fill="y")

        records = list_records()
        self.combo["values"] = records
        if records:
            self.record.set("001_1" if "001_1" in records else records[0])

    def log(self, message: str) -> None:
        self.text.insert("end", message)
        self.text.see("end")

    def run(self, cmd: list[str], done=None) -> None:
        self.text.delete("1.0", "end")
        self.log("$ " + " ".join(cmd) + "\n\n")
        self.status.set("运行中...")

        def worker() -> None:
            flags = subprocess.CREATE_NO_WINDOW if os.name == "nt" else 0
            try:
                proc = subprocess.run(cmd, cwd=ROOT, capture_output=True,
                                      text=True, creationflags=flags)
                output = proc.stdout + proc.stderr
                if not output:
                    output = f"(无输出，退出码 {proc.returncode})"
            except OSError as exc:
                output = str(exc)
            self.root.after(0, lambda: self.finish(output, done))

        threading.Thread(target=worker, daemon=True).start()

    def finish(self, output: str, done) -> None:
        self.log(output)
        self.status.set("完成")
        if done is not None:
            done()

    def run_quick_test(self) -> None:
        self.run([PY, os.path.join(TOOLS, "quick_test.py")])

    def run_alerts(self) -> None:
        if not os.path.exists(DEMO_HR):
            messagebox.showwarning("缺少文件", "examples/hr_demo.csv 不存在")
            return
        self.run([find_sim(), "--replay-hr", DEMO_HR])

    def run_replay(self) -> None:
        if not os.path.exists(PPG_SAMPLE):
            messagebox.showwarning(
                "缺少数据", "data/mendeley/001_1_ppg.csv 不存在")
            return
        self.run([find_sim(), "--replay", PPG_SAMPLE, "--rate", "250"])

    def import_hr(self) -> None:
        """Choose a t_ms,bpm[,quality] CSV and feed it to the alert monitor."""
        path = filedialog.askopenfilename(
            title="选择心率 CSV（t_ms,bpm[,quality]）",
            initialdir=ROOT,
            filetypes=[("CSV files", "*.csv"), ("All files", "*.*")])
        if not path:
            return
        self.run([find_sim(), "--replay-hr", path])

    def import_ppg(self) -> None:
        """Choose a t_ms,ppg CSV, ask for its sampling rate, then replay it."""
        path = filedialog.askopenfilename(
            title="选择 PPG 波形 CSV（t_ms,ppg）",
            initialdir=ROOT,
            filetypes=[("CSV files", "*.csv"), ("All files", "*.*")])
        if not path:
            return
        rate = simpledialog.askfloat(
            "采样率", "这个文件的采样率是多少 Hz？（例如 250）",
            initialvalue=250.0, minvalue=50.0, maxvalue=1000.0,
            parent=self.root)
        if rate is None:
            return
        self.run([find_sim(), "--replay", path, "--rate", f"{rate:g}"])

    def run_plot(self) -> None:
        record = self.record.get()
        if not record:
            messagebox.showwarning("请选择记录", "先在下拉框里选一条记录")
            return
        png = os.path.join(ROOT, "docs", f"hr_compare_{record}.png")
        cmd = [PY, os.path.join(TOOLS, "quick_test.py"),
               "--record", record, "--plot"]
        self.run(cmd, done=lambda: self.open_if_exists(png))

    def open_readme_plot(self) -> None:
        self.open_if_exists(os.path.join(ROOT, "docs", "hr_compare.png"))

    def open_if_exists(self, path: str) -> None:
        if os.path.exists(path):
            open_path(path)
        else:
            messagebox.showwarning("文件不存在", path)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--self-test", action="store_true",
                        help="不打开窗口，只检查数据和程序是否存在")
    args = parser.parse_args()

    if args.self_test:
        records = list_records()
        sim = find_sim()
        print(f"records:    {len(records)}")
        print(f"sim:        {sim} (exists: {os.path.exists(sim)})")
        print(f"demo csv:   {os.path.exists(DEMO_HR)}")
        print(f"ppg sample: {os.path.exists(PPG_SAMPLE)}")
        return 0

    root = tk.Tk()
    DemoApp(root)
    root.mainloop()
    return 0


if __name__ == "__main__":
    sys.exit(main())
