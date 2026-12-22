#!/usr/bin/env python3
"""AGV Encoder — single-file Windows GUI for the EZ-FLASH .AGV encoder.

Built with PyInstaller (--onefile --windowed) into one self-contained
AGV-Encoder.exe: CPython + Tkinter GUI + NumPy + the upstream
agv_batch_encode.py encoder (imported as agv_encoder) + a static
ffmpeg.exe are all inside the exe. No installer, no Python/FFmpeg
install needed on the target machine, works fully offline.

Usage modes:
  AGV-Encoder.exe                  -> open the GUI
  AGV-Encoder.exe video.mp4 ...    -> open the GUI with files queued
                                      (drag-and-drop onto the exe works too)
  AGV-Encoder.exe --agv-encode <encoder args...>
                                   -> hidden headless encode mode used by
                                      the GUI to run each encode in a child
                                      process (clean stdout pipe + cancel).

Encoder: upstream agv_batch_encode.py v4.9f by argie (CC0), vendored in
gbavid/converter/ with a local --vertical addition. FFmpeg is GPLv3;
its license text is bundled inside the exe (FFMPEG-LICENSE.txt).
"""

import os
import queue as queue_mod
import subprocess
import sys
import threading
import tkinter as tk
from tkinter import filedialog, messagebox, ttk

APP_TITLE = "AGV Encoder — EZ-FLASH .AGV SD Video Studio"
APP_VERSION = "1.0.0"

VIDEO_EXTS = {
    ".mp4", ".mkv", ".webm", ".avi", ".mov", ".qt", ".m4v", ".mpg", ".mpeg",
    ".mpe", ".mpv", ".m2v", ".m1v", ".mp2v", ".ts", ".mts", ".m2ts", ".vob",
    ".evo", ".wmv", ".asf", ".flv", ".f4v", ".3gp", ".3g2", ".ogv", ".ogm",
    ".divx", ".rm", ".rmvb", ".dv", ".amv", ".mxf",
}
SUB_EXTS = {".ass", ".ssa", ".srt", ".vtt"}

FPS_CHOICES = [
    ("Original Frame Rate (auto)", "original"),
    ("20 fps (> 5 min Standard)", "20"),
    ("30 fps (2 VBlanks · Max Smooth)", "30"),
    ("24 fps (Anime / Film)", "24"),
    ("25 fps (PAL)", "25"),
    ("15 fps (4 VBlanks)", "15"),
    ("12 fps (5 VBlanks)", "12"),
]
ASPECT_CHOICES = [
    ("Auto DAR · 3:2 Center-Crop", "auto"),
    ("Auto DAR · Letterbox / Fit", "auto|fit"),
    ("Force 16:9 · 3:2 Center-Crop", "16:9"),
    ("Force 16:9 · Letterbox Bars", "16:9|fit"),
    ("Force 4:3 · 3:2 Center-Crop", "4:3"),
    ("Force 4:3 · Pillarbox Bars", "4:3|fit"),
    ("Force 3:2 Full Stretch (No Crop)", "3:2"),
    ("Raw Pixels · Ignore Container DAR", "square"),
]
AUDIO_CHOICES = [
    ("21,024 Hz · Ultra Hi-Fi (Default)", "21024"),
    ("18,157 Hz · High Clarity", "18157"),
    ("16,384 Hz · Standard Balanced", "16384"),
    ("13,379 Hz · Compact Long Video", "13379"),
]
SUBTRACK_CHOICES = [
    ("Auto (English / Default Track)", "auto"),
    ("English", "eng"),
    ("Japanese", "jpn"),
    ("Spanish", "spa"),
    ("French", "fre"),
    ("German", "ger"),
    ("Korean", "kor"),
    ("Chinese", "chi"),
]
FORMAT_CHOICES = [
    (".AGV SD Stream (default)", "agv"),
    (".GBA ROM (standalone)", "gba"),
    ("Both .AGV + .GBA", "both"),
]


def bundle_dir():
    """Directory holding bundled data files (ffmpeg.exe) in frozen and dev runs."""
    meipass = getattr(sys, "_MEIPASS", None)
    if meipass:
        return meipass
    return os.path.dirname(os.path.abspath(__file__))


# ---------------------------------------------------------------------------
# Headless encode mode (child process spawned by the GUI)
# ---------------------------------------------------------------------------

def run_encoder_child(argv):
    """Run the bundled encoder with argv (everything after --agv-encode)."""
    base = bundle_dir()
    # Encoder locates ffmpeg via PATH first; put the bundled copy first.
    path = os.environ.get("PATH", "")
    os.environ["PATH"] = base + os.pathsep + path if path else base
    os.environ.setdefault("PYTHONIOENCODING", "utf-8")
    # Temp files (encoder spool overflow, ffmpeg scratch) belong in the
    # output/video directory, not the system temp folder.
    _dest = None
    _argv = list(argv)
    for _i, _a in enumerate(_argv):
        if _a in ("-o", "--out-dir") and _i + 1 < len(_argv):
            _dest = _argv[_i + 1]
            break
    if _dest is None:
        for _a in _argv:
            if not _a.startswith("-") and os.path.isfile(_a):
                _dest = os.path.dirname(os.path.abspath(_a))
                break
    if _dest:
        _dest = os.path.abspath(_dest)
        try:
            os.makedirs(_dest, exist_ok=True)
        except OSError:
            pass
        # Force (never setdefault): an inherited TEMP/TMP/TMPDIR pointing
        # at the system temp folder must not win. TMPDIR matters because
        # FFmpeg's av_tempfile() checks it before TMP/TEMP. Pinning
        # tempfile.tempdir as well defeats tempfile's cached default,
        # which was already fixed to the system temp before we ran.
        os.environ["TEMP"] = _dest
        os.environ["TMP"] = _dest
        os.environ["TMPDIR"] = _dest
        try:
            import tempfile as _tempfile
            _tempfile._tempdir = None
            _tempfile.tempdir = _tempfile.gettempdir()
        except Exception:
            pass
    try:
        sys.stdout.reconfigure(line_buffering=True)
        sys.stderr.reconfigure(line_buffering=True)
    except Exception:
        pass
    if sys.platform == "win32":
        _orig_popen = subprocess.Popen

        class _Popen(_orig_popen):
            def __init__(self, *args, **kwargs):
                kwargs.setdefault(
                    "creationflags",
                    getattr(subprocess, "CREATE_NO_WINDOW", 0x08000000))
                super().__init__(*args, **kwargs)

        subprocess.Popen = _Popen
    import agv_encoder  # bundled module; imports NumPy from the frozen app
    ffmpeg = os.path.join(base, "ffmpeg.exe")
    if os.path.isfile(ffmpeg):
        agv_encoder.FFMPEG_BIN = ffmpeg
    sys.argv = ["agv_batch_encode.py"] + list(argv)
    try:
        agv_encoder.main()
    except SystemExit:
        raise
    except Exception:
        import traceback
        traceback.print_exc()
        return 1
    return 0


# ---------------------------------------------------------------------------
# GUI
# ---------------------------------------------------------------------------

class AgvEncoderApp:
    def __init__(self, root):
        self.root = root
        root.title(APP_TITLE)
        root.geometry("1020x820")
        root.minsize(760, 600)

        self.items = []  # [{"video": path, "sub": path|None, "status": str}]
        self._sel_item = None
        self._top_items = 0  # queue lines currently rendered at the top of the text box
        self.events = queue_mod.Queue()
        self.child = None
        self.cancel_requested = False
        self.encoding = False

        self._build_ui()
        self._render_top()
        self._poll_events()
        self._log("AGV Encoder ready. Add videos above, adjust settings, then Encode All.\n")

    # -- layout ------------------------------------------------------------

    def _build_ui(self):
        pad = {"padx": 8, "pady": 4}
        main = tk.Frame(self.root)
        main.pack(fill="both", expand=True, padx=10, pady=8)

        tk.Label(
            main, anchor="w",
            text="EZ-FLASH .AGV SD Video Studio",
            font=("Segoe UI", 11, "bold"),
        ).pack(fill="x")
        tk.Label(
            main, anchor="w", wraplength=980,
            text="Add one or more videos (subtitles paired by matching file name, or "
                 "auto-found next to the video), pick settings, then Encode All. "
                 "You can also drag files onto AGV-Encoder.exe.",
        ).pack(fill="x", pady=(0, 6))

        # Settings grid -----------------------------------------------------
        settings = tk.LabelFrame(main, text="Encode settings")
        settings.pack(fill="x", pady=(0, 8))
        for col in range(4):
            settings.columnconfigure(col, weight=1)

        self.var_fps = tk.StringVar(value="original")
        self.var_vertical = tk.BooleanVar(value=False)
        self.var_aspect = tk.StringVar(value="auto")
        self._settings_cell(settings, 0, 0, "Frame Rate", self.var_fps, FPS_CHOICES)
        tk.Checkbutton(settings, text="Vertical Video (90° CCW TATE)",
                       variable=self.var_vertical).grid(row=1, column=0, sticky="w", padx=8, pady=2)
        self._settings_cell(settings, 0, 1, "Aspect Ratio & 240x160 Framing", self.var_aspect, ASPECT_CHOICES)

        bit_frm = tk.Frame(settings)
        bit_frm.grid(row=0, column=2, sticky="ew", padx=8, pady=2)
        tk.Label(bit_frm, text="Bitrate (kbps)").pack(anchor="w")
        self.var_kbps = tk.StringVar(value="150")
        tk.Entry(bit_frm, textvariable=self.var_kbps, width=10).pack(anchor="w")
        self.var_bitrate_auto = tk.BooleanVar(value=False)
        self.var_live_action = tk.BooleanVar(value=False)
        tk.Checkbutton(settings, text="Auto bitrate (script default)",
                       variable=self.var_bitrate_auto).grid(row=1, column=2, sticky="w", padx=8, pady=2)
        tk.Checkbutton(settings, text="Live Action (+30% size est.)",
                       variable=self.var_live_action).grid(row=2, column=2, sticky="w", padx=8, pady=2)

        cs_frm = tk.Frame(settings)
        cs_frm.grid(row=0, column=3, sticky="ew", padx=8, pady=2)
        tk.Label(cs_frm, text="GBA Contrast / Saturation").pack(anchor="w")
        row = tk.Frame(cs_frm)
        row.pack(anchor="w")
        self.var_contrast = tk.StringVar(value="1.10")
        self.var_saturation = tk.StringVar(value="1.25")
        tk.Entry(row, textvariable=self.var_contrast, width=8).pack(side="left")
        tk.Entry(row, textvariable=self.var_saturation, width=8).pack(side="left", padx=(4, 0))

        sub_frm = tk.Frame(settings)
        sub_frm.grid(row=3, column=0, sticky="ew", padx=8, pady=2)
        tk.Label(sub_frm, text="Sub Height % / Outline (px)").pack(anchor="w")
        srow = tk.Frame(sub_frm)
        srow.pack(anchor="w")
        self.var_sub_height = tk.StringVar(value="8.0")
        self.var_sub_outline = tk.StringVar(value="2")
        tk.Entry(srow, textvariable=self.var_sub_height, width=8).pack(side="left")
        tk.Entry(srow, textvariable=self.var_sub_outline, width=8).pack(side="left", padx=(4, 0))

        self.var_include_subs = tk.BooleanVar(value=True)
        tk.Checkbutton(settings, text="Include / Burn Subtitles",
                       variable=self.var_include_subs).grid(row=4, column=0, sticky="w", padx=8, pady=2)
        self.var_sub_track = tk.StringVar(value="auto")
        self._settings_cell(settings, 4, 1, "Subtitle Track", self.var_sub_track, SUBTRACK_CHOICES)
        self.var_plain_white = tk.BooleanVar(value=True)
        tk.Checkbutton(settings, text="Plain White + Black Outline",
                       variable=self.var_plain_white).grid(row=5, column=0, sticky="w", padx=8, pady=2)

        self.var_audio = tk.StringVar(value="21024")
        self._settings_cell(settings, 3, 1, "Audio Rate", self.var_audio, AUDIO_CHOICES)
        self.var_voice = tk.BooleanVar(value=False)
        tk.Checkbutton(settings, text="Voice / Lecture Compression",
                       variable=self.var_voice).grid(row=5, column=1, sticky="w", padx=8, pady=2)

        self.var_format = tk.StringVar(value="agv")
        self._settings_cell(settings, 3, 2, "Output Format", self.var_format, FORMAT_CHOICES)
        self.var_overwrite = tk.BooleanVar(value=True)
        tk.Checkbutton(settings, text="Overwrite existing outputs",
                       variable=self.var_overwrite).grid(row=4, column=2, sticky="w", padx=8, pady=2)

        # Queue buttons (the queue itself is shown at the top of the log box)
        buttons = tk.Frame(main)
        buttons.pack(fill="x", pady=(0, 4))
        tk.Button(buttons, text="Add Videos…", command=self._browse_files).pack(side="left")
        tk.Button(buttons, text="Remove Selected", command=self._remove_selected).pack(side="left", padx=6)
        tk.Button(buttons, text="Clear Queue", command=self._clear_queue).pack(side="left")

        # Output folder -----------------------------------------------------
        out_frm = tk.Frame(main)
        out_frm.pack(fill="x", pady=(0, 8))
        tk.Label(out_frm, text="Output Folder:").pack(side="left")
        self.var_out_dir = tk.StringVar(value="")
        tk.Entry(out_frm, textvariable=self.var_out_dir).pack(side="left", fill="x", expand=True, padx=6)
        tk.Button(out_frm, text="Browse…", command=self._browse_out_dir).pack(side="left")
        tk.Button(out_frm, text="Open", command=self._open_out_dir).pack(side="left", padx=(6, 0))
        tk.Label(out_frm, text="(empty = same folder as each video)").pack(side="left", padx=6)

        # Actions + log -----------------------------------------------------
        act = tk.Frame(main)
        act.pack(fill="x", pady=(0, 8))
        self.btn_encode = tk.Button(act, text="⚡ Encode All", command=self._start_encode, state="disabled")
        self.btn_encode.pack(side="left")
        self.btn_cancel = tk.Button(act, text="⏹ Cancel", command=self._cancel_encode, state="disabled")
        self.btn_cancel.pack(side="left", padx=6)
        self.var_status = tk.StringVar(value="")
        tk.Label(act, textvariable=self.var_status).pack(side="left", padx=8)

        self.log_text = tk.Text(main, height=14, wrap="none", font=("Consolas", 9))
        self.log_text.pack(fill="both", expand=True)
        self.log_text.tag_configure("qsel", background="#3a3a3f")
        self.log_text.bind("<Button-1>", self._on_text_click)

        tk.Label(
            main, anchor="w", wraplength=980,
            text="AGV encoder by argie (CC0), with a local vertical-video addition. "
                 "FFmpeg is GPLv3.",
        ).pack(fill="x", pady=(6, 0))

    def _settings_cell(self, parent, row, col, label, var, choices):
        frm = tk.Frame(parent)
        frm.grid(row=row, column=col, sticky="ew", padx=8, pady=2)
        tk.Label(frm, text=label).pack(anchor="w")
        labels = {value: text for text, value in choices}
        combo = ttk.Combobox(frm, state="readonly", width=34)
        combo["values"] = [text for text, _ in choices]
        combo.set(labels.get(var.get(), choices[0][0]))
        combo.pack(fill="x")

        def _pick(_event=None):
            text = combo.get()
            for t, v in choices:
                if t == text:
                    var.set(v)
                    break

        combo.bind("<<ComboboxSelected>>", _pick)

    # -- queue handling ----------------------------------------------------

    def add_paths(self, paths):
        subs_by_stem = {}
        videos = []
        for p in paths:
            ext = os.path.splitext(p)[1].lower()
            stem = os.path.splitext(os.path.basename(p))[0].lower()
            if ext in SUB_EXTS:
                subs_by_stem[stem] = p
            elif ext in VIDEO_EXTS:
                videos.append(p)
        added = 0
        for v in videos:
            if any(it["video"] == v for it in self.items):
                continue
            stem = os.path.splitext(os.path.basename(v))[0].lower()
            sub = subs_by_stem.get(stem)
            if sub is None:
                # Auto-pair: same-stem subtitle sitting next to the video.
                folder = os.path.dirname(v)
                for ext in (".ass", ".ssa", ".srt", ".vtt"):
                    cand = os.path.join(folder, os.path.splitext(os.path.basename(v))[0] + ext)
                    if os.path.isfile(cand):
                        sub = cand
                        break
            self.items.append({"video": v, "sub": sub, "status": "queued"})
            added += 1
            try:
                size = os.path.getsize(v)
                size_txt = f" ({size / (1024 * 1024):.1f} MiB)" if size >= 1024 * 1024 else f" ({size} B)"
            except OSError:
                size_txt = ""
            self._log(f"Queued: {os.path.basename(v)}{size_txt}"
                      + (f" + {os.path.basename(sub)}" if sub else "") + "\n")
        if not added and paths:
            self._log("No new videos added (unsupported type or already queued).\n")
        self._render_top()
        self._update_controls()

    def _render_top(self):
        # The single display box: queue title + one live status line per
        # item at the top (rewritten in place), encoder log below.
        t = self.log_text
        t.delete("1.0", f"{3 + self._top_items}.0")
        n = len(self.items)
        lines = [f"Queue ({n} video{'s' if n != 1 else ''}):\n"]
        for it in self.items:
            label = os.path.basename(it["video"])
            if it["sub"]:
                label += "  + " + os.path.basename(it["sub"])
            lines.append(f"[{it['status']}] {label}\n")
        lines.append("\n")
        t.insert("1.0", "".join(lines))
        self._top_items = n
        if self._sel_item is not None and 0 <= self._sel_item < n:
            line = 2 + self._sel_item
            t.tag_add("qsel", f"{line}.0", f"{line}.end")

    def _on_text_click(self, event):
        if self.encoding:
            return
        try:
            line = int(self.log_text.index(f"@{event.x},{event.y}").split(".")[0])
        except (tk.TclError, ValueError):
            return
        idx = line - 2
        if 0 <= idx < len(self.items):
            self._sel_item = idx
            self._render_top()

    def _update_controls(self):
        self.btn_encode.config(state="normal" if (self.items and not self.encoding) else "disabled")
        self.btn_cancel.config(state="normal" if self.encoding else "disabled")

    def _browse_files(self):
        if self.encoding:
            return
        paths = filedialog.askopenfilenames(
            title="Select videos (and optional subtitle files)",
            filetypes=[
                ("Videos + subtitles", "*.mp4 *.mkv *.webm *.avi *.mov *.m4v *.mpg *.mpeg "
                                       "*.ts *.wmv *.flv *.3gp *.ass *.ssa *.srt *.vtt"),
                ("All files", "*.*"),
            ],
        )
        if paths:
            self.add_paths(list(paths))

    def _remove_selected(self):
        if self.encoding or not self.items:
            return
        idx = self._sel_item
        if idx is None or not (0 <= idx < len(self.items)):
            idx = len(self.items) - 1
        del self.items[idx]
        self._sel_item = None
        self._render_top()
        self._update_controls()

    def _clear_queue(self):
        if self.encoding:
            return
        self.items = []
        self._sel_item = None
        self._render_top()
        self._update_controls()
        self.var_status.set("")

    def _browse_out_dir(self):
        folder = filedialog.askdirectory(title="Select output folder")
        if folder:
            self.var_out_dir.set(folder)

    def _open_out_dir(self):
        folder = self.var_out_dir.get().strip()
        if not folder and self.items:
            folder = os.path.dirname(self.items[0]["video"])
        if folder and os.path.isdir(folder):
            try:
                os.startfile(folder)  # Windows
            except AttributeError:
                subprocess.Popen(["xdg-open", folder])

    # -- encoding ----------------------------------------------------------

    def _collect_settings(self):
        return {
            "fps": self.var_fps.get(),
            "vertical": self.var_vertical.get(),
            "aspect": self.var_aspect.get(),
            "kbps": self.var_kbps.get().strip(),
            "bitrate_auto": self.var_bitrate_auto.get(),
            "contrast": self.var_contrast.get().strip(),
            "saturation": self.var_saturation.get().strip(),
            "sub_height": self.var_sub_height.get().strip(),
            "sub_outline": self.var_sub_outline.get().strip(),
            "include_subs": self.var_include_subs.get(),
            "sub_track": self.var_sub_track.get(),
            "plain_white": self.var_plain_white.get(),
            "audio_rate": self.var_audio.get(),
            "voice": self.var_voice.get(),
            "format": self.var_format.get(),
            "overwrite": self.var_overwrite.get(),
            "out_dir": self.var_out_dir.get().strip() or None,
        }

    @staticmethod
    def _build_args(settings, video_path, sub_path):
        args = []
        if settings["fps"] and settings["fps"] != "original":
            args += ["--fps", str(settings["fps"])]
        if settings["vertical"]:
            args.append("--vertical")
        if settings["aspect"]:
            ar, _, fit = settings["aspect"].partition("|")
            if ar:
                args += ["--ar", ar]
            if fit == "fit":
                args.append("--letterbox")
        if not settings["bitrate_auto"] and settings["kbps"]:
            args += ["--kbps", str(settings["kbps"])]
        if settings["contrast"]:
            args += ["--contrast", str(settings["contrast"])]
        if settings["saturation"]:
            args += ["--saturation", str(settings["saturation"])]
        if settings["include_subs"]:
            if sub_path:
                args += ["--subs", sub_path]
            if settings["sub_track"] and settings["sub_track"] != "auto":
                args += ["--sub-lang", settings["sub_track"]]
            if settings["sub_height"]:
                args += ["--sub-height", str(settings["sub_height"])]
            if settings["sub_outline"]:
                args += ["--sub-outline", str(settings["sub_outline"])]
            if not settings["plain_white"]:
                args.append("--keep-sub-colors")
        else:
            args.append("--no-subs")
        if settings["audio_rate"]:
            args += ["--rate", str(settings["audio_rate"])]
        if settings["voice"]:
            args.append("--voice")
        if settings["format"] == "gba":
            args.append("--gba")
        elif settings["format"] == "both":
            args.append("--both")
        else:
            args.append("--agv")
        if settings["out_dir"]:
            args += ["--out-dir", settings["out_dir"]]
        if settings["overwrite"]:
            args.append("--overwrite")
        args.append(video_path)
        return args

    def _start_encode(self):
        if self.encoding or not self.items:
            return
        for it in self.items:
            if it["status"] in ("error", "cancelled"):
                it["status"] = "queued"
        self.encoding = True
        self.cancel_requested = False
        self._render_top()
        self._update_controls()
        self.var_status.set("Encoding…")
        self._log(f"\n=== Encoding {len(self.items)} file(s) ===\n")
        settings = self._collect_settings()
        worker = threading.Thread(
            target=self._encode_worker, args=(settings, list(self.items)), daemon=True)
        worker.start()

    def _encode_worker(self, settings, items):
        # Strip env vars the encoder reads as defaults so stray shell
        # variables cannot silently override GUI choices; prepend bundled
        # ffmpeg dir so its PATH search finds our copy first.
        env = dict(os.environ)
        for key in ("INPUT_PATH", "OUTPUT_DIR", "FORMAT_FLAG", "FPS", "ASPECT",
                    "SUB_FONT", "SUB_LANG", "LETTERBOX", "KEEP_SUB_COLORS",
                    "NO_SUBS", "OVERWRITE", "NO_RECURSIVE", "AUDIO_RATE",
                    "VOICE_COMP"):
            env.pop(key, None)
        base = bundle_dir()
        env["PATH"] = base + os.pathsep + env.get("PATH", "")
        env["PYTHONIOENCODING"] = "utf-8"
        env["PYTHONUNBUFFERED"] = "1"

        for idx, item in enumerate(items):
            if self.cancel_requested:
                break
            self.events.put(("status", idx, "encoding"))
            args = self._build_args(settings, item["video"], item["sub"])
            self.events.put(("log", f"$ AGV-Encoder --agv-encode {' '.join(args)}\n", None))
            _dest = os.path.abspath(
                settings["out_dir"] or os.path.dirname(os.path.abspath(item["video"])))
            try:
                # Must exist before launch: the onefile bootloader
                # extracts the child exe into %TEMP%/_MEI... first.
                os.makedirs(_dest, exist_ok=True)
            except OSError:
                pass
            env["TEMP"] = _dest
            env["TMP"] = _dest
            env["TMPDIR"] = _dest
            popen_kw = {}
            if sys.platform == "win32":
                popen_kw["creationflags"] = getattr(
                    subprocess, "CREATE_NO_WINDOW", 0x08000000)
            try:
                proc = subprocess.Popen(
                    [sys.executable, "--agv-encode"] + args,
                    stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                    env=env, bufsize=0, **popen_kw,
                )
            except OSError as exc:
                self.events.put(("log", f"ERROR: failed to start encoder: {exc}\n", None))
                self.events.put(("status", idx, "error"))
                continue
            self.child = proc
            assert proc.stdout is not None
            buf = b""
            while True:
                chunk = os.read(proc.stdout.fileno(), 4096)
                if not chunk:
                    break
                buf += chunk
                while b"\n" in buf:
                    raw, buf = buf.split(b"\n", 1)
                    self.events.put(("log", raw.decode("utf-8", "replace").rstrip("\r") + "\n", None))
            if buf:
                self.events.put(("log", buf.decode("utf-8", "replace").rstrip("\r") + "\n", None))
            code = proc.wait()
            self.child = None
            if self.cancel_requested:
                self.events.put(("status", idx, "cancelled"))
                break
            self.events.put(("status", idx, "done" if code == 0 else "error"))
        self.events.put(("finished", None, None))

    def _cancel_encode(self):
        self.cancel_requested = True
        proc = self.child
        if proc is not None and proc.poll() is None:
            if sys.platform.startswith("win"):
                subprocess.Popen(
                    ["taskkill", "/pid", str(proc.pid), "/T", "/F"],
                    stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                    creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0x08000000))
            else:
                proc.terminate()

    # -- event pump ----------------------------------------------------------

    def _log(self, text):
        self.log_text.insert(tk.END, text)
        self.log_text.see(tk.END)

    def _handle_event(self, ev):
        kind = ev[0]
        if kind == "log":
            self._log(ev[1])
        elif kind == "status":
            idx, status = ev[1], ev[2]
            if 0 <= idx < len(self.items):
                self.items[idx]["status"] = status
                self._render_top()
                if status == "encoding":
                    self.var_status.set(f"Encoding {os.path.basename(self.items[idx]['video'])}…")
        elif kind == "finished":
            self.encoding = False
            self._render_top()
            self._update_controls()
            if self.cancel_requested:
                self.var_status.set("Cancelled.")
                self._log("\n=== Encoding cancelled ===\n")
            else:
                done = sum(1 for it in self.items if it["status"] == "done")
                self.var_status.set(f"Done: {done}/{len(self.items)} encoded.")
                self._log(f"\n=== Batch complete: {done}/{len(self.items)} succeeded ===\n")

    def _poll_events(self):
        # Never let one bad event kill the pump: guard each event and
        # always reschedule (a dead pump froze all status updates).
        try:
            while True:
                try:
                    ev = self.events.get_nowait()
                except queue_mod.Empty:
                    break
                try:
                    self._handle_event(ev)
                except Exception:
                    pass
        finally:
            self.root.after(100, self._poll_events)

def main():
    if len(sys.argv) > 1 and sys.argv[1] == "--agv-encode":
        return run_encoder_child(sys.argv[2:])

    root = tk.Tk()
    app = AgvEncoderApp(root)
    # Files passed on the command line (e.g. dragged onto the exe) start queued.
    initial = [p for p in sys.argv[1:]
               if os.path.splitext(p)[1].lower() in VIDEO_EXTS | SUB_EXTS]
    if initial:
        app.add_paths(initial)
    root.mainloop()
    return 0


if __name__ == "__main__":
    sys.exit(main())
