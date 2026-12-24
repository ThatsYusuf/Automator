"""Automator Studio: local macro inspection and editing. No global hooks."""
import os
import subprocess
import tkinter as tk
from tkinter import ttk, filedialog, messagebox
from pathlib import Path
from macro_format import Event, load, save, validate, MAX_EVENTS

ROOT = Path(__file__).resolve().parent.parent
NAMES = {"M":"Move pointer", "D":"Mouse down", "U":"Mouse up",
         "K":"Key down", "R":"Key up", "W":"Scroll"}
PAGE = 500

class Studio(tk.Tk):
    def __init__(self):
        super().__init__()
        self.title("Automator Studio")
        self.geometry("920x630")
        self.minsize(740, 500)
        self.configure(bg="#101822")
        self.events = []
        self.path = None
        self.dirty = False
        self.page = 0
        self.child = None
        self.protocol("WM_DELETE_WINDOW", self.close)
        style = ttk.Style(self)
        style.theme_use("clam")
        style.configure(".", font=("Segoe UI", 10))
        style.configure("TFrame", background="#101822")
        style.configure("TLabel", background="#101822", foreground="#dce6f0")
        style.configure("TButton", padding=(11, 7))
        style.configure("Treeview", background="#172535", fieldbackground="#172535",
                        foreground="#e0eaf5", rowheight=29)
        style.map("Treeview", background=[("selected", "#276b8b")])
        style.configure("Treeview.Heading", background="#26384b", foreground="#eef6fc")
        root = ttk.Frame(self, padding=22)
        root.pack(fill="both", expand=True)
        head = ttk.Frame(root)
        head.pack(fill="x")
        ttk.Label(head, text="AUTOMATOR", font=("Segoe UI", 22, "bold")).pack(side="left")
        ttk.Label(head, text="  /  STUDIO", foreground="#72d9e0").pack(side="left")
        ttk.Button(head, text="Open in Quick", command=self.launch).pack(side="right")
        self.name = tk.StringVar(value="Untitled macro")
        ttk.Label(root, textvariable=self.name, font=("Segoe UI", 12)).pack(anchor="w", pady=(12, 4))
        bar = ttk.Frame(root)
        bar.pack(fill="x", pady=(0, 14))
        for title, fn in [("New", self.new), ("Open", self.open), ("Save", self.save),
                          ("Save as", lambda: self.save(True)), ("Add action", self.add),
                          ("Edit", self.edit), ("Delete", self.delete)]:
            ttk.Button(bar, text=title, command=fn).pack(side="left", padx=(0, 5))
        body = ttk.Frame(root)
        body.pack(fill="both", expand=True)
        self.tree = ttk.Treeview(body, columns=("n", "delay", "action", "a", "b"), show="headings", selectmode="browse")
        for col, name, width in [("n","#",55),("delay","Delay (ms)",120),("action","Action",220),("a","Argument A",100),("b","Argument B",100)]:
            self.tree.heading(col, text=name)
            self.tree.column(col, width=width, anchor="w")
        self.tree.pack(side="left", fill="both", expand=True)
        scroll = ttk.Scrollbar(body, orient="vertical", command=self.tree.yview)
        scroll.pack(side="right", fill="y")
        self.tree.configure(yscrollcommand=scroll.set)
        self.tree.bind("<Double-1>", lambda _: self.edit())
        footer = ttk.Frame(root)
        footer.pack(fill="x", pady=(14, 0))
        self.stats = tk.StringVar()
        ttk.Label(footer, textvariable=self.stats).pack(side="left")
        ttk.Button(footer, text="Next", command=lambda: self.change_page(1)).pack(side="right")
        ttk.Button(footer, text="Previous", command=lambda: self.change_page(-1)).pack(side="right", padx=6)
        ttk.Label(root, text="Macros stay on this device. Inspect unfamiliar macros before playback.",
                  foreground="#93a9bf").pack(anchor="w", pady=(10, 0))
        self.refresh()

    def refresh(self):
        self.page = min(self.page, max(0, (len(self.events)-1)//PAGE))
        self.tree.delete(*self.tree.get_children())
        start = self.page * PAGE
        for i, e in enumerate(self.events[start:start+PAGE], start):
            self.tree.insert("", "end", iid=str(i), values=(i+1, f"{e.us/1000:.3f}", NAMES[e.kind], e.a, e.b))
        duration = sum(e.us for e in self.events)/1_000_000
        self.stats.set(f"{len(self.events):,} events   •   {duration:.2f}s   •   Page {self.page+1}")
        self.name.set((self.path.name if self.path else "Untitled macro")+(" *" if self.dirty else ""))

    def change_page(self, amount):
        self.page = max(0, self.page+amount)
        self.refresh()

    def confirm(self):
        if not self.dirty:
            return True
        answer = messagebox.askyesnocancel("Unsaved changes", "Save changes before continuing?")
        return False if answer is None else self.save() if answer else True

    def new(self):
        if self.confirm():
            self.events, self.path, self.dirty, self.page = [], None, False, 0
            self.refresh()

    def open(self):
        if not self.confirm():
            return
        path = filedialog.askopenfilename(filetypes=[("Automator macro", "*.automacro")])
        if path:
            try:
                events = load(path)
                self.events, self.path, self.dirty, self.page = events, Path(path), False, 0
                self.refresh()
            except (OSError, ValueError) as e:
                messagebox.showerror("Cannot open macro", str(e))

    def save(self, as_new=False):
        path = None if as_new else self.path
        if path is None:
            selected = filedialog.asksaveasfilename(defaultextension=".automacro", filetypes=[("Automator macro", "*.automacro")])
            if not selected:
                return False
            path = Path(selected)
        try:
            save(path, self.events)
            self.path, self.dirty = path, False
            self.refresh()
            return True
        except (OSError, ValueError) as e:
            messagebox.showerror("Cannot save macro", str(e))
            return False

    def selected(self):
        s = self.tree.selection()
        return int(s[0]) if s else None

    def add(self):
        if len(self.events) >= MAX_EVENTS:
            return messagebox.showerror("Limit reached", "100,000 events maximum.")
        self.editor(None)

    def edit(self):
        i = self.selected()
        if i is not None:
            self.editor(i)

    def delete(self):
        i = self.selected()
        if i is not None:
            del self.events[i]
            self.dirty = True
            self.refresh()

    def editor(self, i):
        e = self.events[i] if i is not None else Event(100000, "M", 0, 0)
        dlg = tk.Toplevel(self)
        dlg.title("Edit action" if i is not None else "Add action")
        dlg.configure(bg="#101822")
        dlg.transient(self)
        dlg.grab_set()
        area = ttk.Frame(dlg, padding=18)
        area.pack(fill="both", expand=True)
        kind = tk.StringVar(value=e.kind)
        delay = tk.StringVar(value=str(e.us))
        a = tk.StringVar(value=str(e.a))
        b = tk.StringVar(value=str(e.b))
        for row, (label, var) in enumerate([("Action", kind), ("Delay (microseconds)", delay), ("Argument A", a), ("Argument B", b)]):
            ttk.Label(area, text=label).grid(row=row, column=0, sticky="w", pady=6)
            field = ttk.Combobox(area, textvariable=var, values=list(NAMES), state="readonly") if row==0 else ttk.Entry(area, textvariable=var)
            field.grid(row=row, column=1, sticky="ew", padx=8)
        ttk.Label(area, text="M: x/y | D/U: button 1–3 | K/R: virtual key and extended flag 0/1\nW: wheel delta, 0. F8–F10 reserved.", wraplength=410).grid(row=4, columnspan=2, sticky="w", pady=8)
        def commit():
            try:
                updated = Event(int(delay.get()), kind.get(), int(a.get()), int(b.get()))
                copy = self.events.copy()
                if i is None:
                    copy.append(updated)
                else:
                    copy[i] = updated
                validate(copy)
                self.events, self.dirty = copy, True
                if i is None:
                    self.page = (len(copy)-1)//PAGE
                self.refresh()
                dlg.destroy()
            except ValueError as err:
                messagebox.showerror("Invalid action", str(err), parent=dlg)
        ttk.Button(area, text="Apply", command=commit).grid(row=5, column=1, sticky="e")

    def launch(self):
        if os.name != "nt":
            return messagebox.showinfo("Windows required", "Quick uses native Windows APIs.")
        if self.child is not None and self.child.poll() is None:
            return messagebox.showinfo("Quick already open", "Close the existing Quick window before opening another.")
        if self.dirty or self.path is None:
            if not self.save():
                return
        exe = ROOT / "bin" / "AutomatorQuick.exe"
        if not exe.is_file():
            return messagebox.showerror("Quick not built", "Run build-windows.cmd in a Visual Studio Developer Command Prompt.")
        try:
            self.child = subprocess.Popen([str(exe), str(self.path)], cwd=str(ROOT))
        except OSError as e:
            messagebox.showerror("Cannot launch Quick", str(e))

    def close(self):
        if self.confirm():
            self.destroy()

if __name__ == "__main__":
    Studio().mainloop()
