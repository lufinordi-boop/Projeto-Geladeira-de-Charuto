"""Painel supervisorio - Geladeira de Charutos (Pico + Peltier).
Uso:  python painel.py            (abre a janela; escolha a porta COM do HC-05 e clique Conectar)
      python painel.py --sim      (modo simulacao, sem hardware)
"""
import sys
import time
import csv
import queue
import threading
import tkinter as tk
from tkinter import ttk, messagebox, filedialog

from matplotlib.backends.backend_tkagg import FigureCanvasTkAgg

from nucleo import parse_linha, taxa_queda, SimuladorGeladeira, SP_MIN, SP_MAX, PWM_MAX
from graficos import Graficos

try:
    import serial
    import serial.tools.list_ports as lp
except ImportError:
    serial = None
    lp = None

JANELAS = {"2 min": 120, "5 min": 300, "10 min": 600, "30 min": 1800, "Tudo": None}


class Painel(tk.Tk):
    def __init__(self, sim=False):
        super().__init__()
        self.title("Geladeira de Charutos - Painel supervisório")
        self.geometry("1200x780")
        self.fila = queue.Queue()
        self.ser = None
        self.thread = None
        self.rodando = False
        self.sim = None
        self.t0 = None
        self.dados = {k: [] for k in ("t", "ntc", "dht", "h", "sp", "pwm")}
        self.csv_f = None
        self.csv_w = None
        self.ultimo = None
        self._montar()
        self._atualizar_portas()
        if sim:
            self.var_porta.set("SIMULAÇÃO")
            self.conectar()
        self.after(200, self._tick)
        self.protocol("WM_DELETE_WINDOW", self._fechar)

    # ---------------- interface ----------------
    def _montar(self):
        topo = ttk.Frame(self, padding=6)
        topo.pack(fill="x")
        ttk.Label(topo, text="Porta:").pack(side="left")
        self.var_porta = tk.StringVar()
        self.cb = ttk.Combobox(topo, textvariable=self.var_porta, width=22, state="readonly")
        self.cb.pack(side="left", padx=4)
        ttk.Button(topo, text="↻", width=3, command=self._atualizar_portas).pack(side="left")
        self.btn_con = ttk.Button(topo, text="Conectar", command=self.conectar)
        self.btn_con.pack(side="left", padx=6)
        self.lbl_status = ttk.Label(topo, text="Desconectado", foreground="gray")
        self.lbl_status.pack(side="left", padx=8)
        ttk.Label(topo, text="Janela:").pack(side="right")
        self.var_jan = tk.StringVar(value="5 min")
        ttk.Combobox(topo, textvariable=self.var_jan, values=list(JANELAS), width=7, state="readonly").pack(side="right", padx=4)

        corpo = ttk.Frame(self)
        corpo.pack(fill="both", expand=True)
        lado = ttk.Frame(corpo, padding=8, width=260)
        lado.pack(side="left", fill="y")
        lado.pack_propagate(False)

        box = ttk.LabelFrame(lado, text="Leituras atuais", padding=8)
        box.pack(fill="x")
        self.v = {k: tk.StringVar(value="--") for k in ("ntc", "dht", "h", "sp", "pwm", "modo", "taxa", "rntc")}
        for rot, k in (("Temp. NTC (controle)", "ntc"), ("Temp. DHT11", "dht"), ("Umidade", "h"),
                       ("Setpoint", "sp"), ("Peltier PWM", "pwm"), ("Modo", "modo"), ("Taxa NTC (último min)", "taxa"), ("R do NTC", "rntc")):
            r = ttk.Frame(box)
            r.pack(fill="x", pady=1)
            ttk.Label(r, text=rot).pack(side="left")
            lbl = ttk.Label(r, textvariable=self.v[k], font=("Segoe UI", 11, "bold"))
            lbl.pack(side="right")
            if k == "pwm":
                self.lbl_pwm = lbl

        ctl = ttk.LabelFrame(lado, text="Controle automático", padding=8)
        ctl.pack(fill="x", pady=10)
        ttk.Label(ctl, text="Setpoint (°C), %g a %g:" % (SP_MIN, SP_MAX)).pack(anchor="w")
        self.var_sp = tk.StringVar(value="18.0")
        e = ttk.Entry(ctl, textvariable=self.var_sp, width=8)
        e.pack(anchor="w", pady=3)
        e.bind("<Return>", lambda _e: self.enviar_sp())
        ttk.Button(ctl, text="Aplicar setpoint (AUTO)", command=self.enviar_sp).pack(fill="x")

        man = ttk.LabelFrame(lado, text="Teste manual do Peltier", padding=8)
        man.pack(fill="x")
        self.var_man = tk.DoubleVar(value=0)
        ttk.Scale(man, from_=0, to=PWM_MAX, variable=self.var_man, command=lambda _v: self.lbl_man.config(text="%d %%" % self.var_man.get())).pack(fill="x")
        self.lbl_man = ttk.Label(man, text="0 %")
        self.lbl_man.pack(anchor="w")
        ttk.Button(man, text="Enviar PWM manual", command=self.enviar_man).pack(fill="x", pady=2)
        ttk.Button(man, text="Desligar Peltier (0 %)", command=lambda: self.enviar_man(0)).pack(fill="x")

        cal = ttk.LabelFrame(lado, text="Calibração do NTC", padding=8)
        cal.pack(fill="x", pady=(10, 0))
        ttk.Button(cal, text="Calibrar NTC (1 ponto)", command=self.calibrar).pack(fill="x")
        ttk.Label(cal, text="Peltier desligado e tudo\nem equilíbrio antes de calibrar.", foreground="gray").pack(anchor="w")

        ttk.Button(lado, text="Limpar gráficos", command=self.limpar).pack(fill="x", pady=(10, 2))
        self.var_csv = tk.BooleanVar(value=False)
        ttk.Checkbutton(lado, text="Gravar CSV", variable=self.var_csv, command=self._toggle_csv).pack(anchor="w")
        ttk.Button(lado, text="Salvar PNG do gráfico", command=self.salvar_png).pack(fill="x", pady=2)

        self.g = Graficos()
        self.canvas = FigureCanvasTkAgg(self.g.fig, master=corpo)
        self.canvas.get_tk_widget().pack(side="left", fill="both", expand=True)

    # ---------------- conexao ----------------
    def _atualizar_portas(self):
        portas = [p.device + " - " + (p.description or "") for p in lp.comports()] if lp else []
        portas.append("SIMULAÇÃO")
        self.cb["values"] = portas
        if not self.var_porta.get():
            self.var_porta.set(portas[0])

    def conectar(self):
        if self.rodando:
            self.desconectar()
            return
        sel = self.var_porta.get()
        self.limpar()
        if sel.startswith("SIMULA"):
            self.sim = SimuladorGeladeira(sp=float(self.var_sp.get().replace(",", ".") or 18))
            self.ser = None
        else:
            if serial is None:
                messagebox.showerror("Erro", "Instale o pyserial:  pip install pyserial")
                return
            porta = sel.split(" - ")[0]
            try:
                self.ser = serial.Serial(porta, 9600, timeout=0.2)
            except Exception as ex:
                messagebox.showerror("Erro ao abrir a porta", str(ex))
                return
            self.sim = None
        self.rodando = True
        self.t0 = time.time()
        self.thread = threading.Thread(target=self._leitor, daemon=True)
        self.thread.start()
        self.btn_con.config(text="Desconectar")
        self.lbl_status.config(text="Conectado: " + sel.split(" - ")[0], foreground="green")

    def desconectar(self):
        self.rodando = False
        if self.thread:
            self.thread.join(timeout=1.5)
        if self.ser:
            try:
                self.ser.close()
            except Exception:
                pass
        self.ser = None
        self.sim = None
        self.btn_con.config(text="Conectar")
        self.lbl_status.config(text="Desconectado", foreground="gray")

    def _leitor(self):
        buf = b""
        while self.rodando:
            if self.sim:
                self.fila.put(self.sim.passo(1.0))
                time.sleep(0.25)          # simulacao 4x mais rapida que o tempo real
                continue
            try:
                buf += self.ser.read(256)
            except Exception:
                self.fila.put("ERRO")
                return
            while b"\n" in buf:
                linha, buf = buf.split(b"\n", 1)
                a = parse_linha(linha.decode("ascii", "ignore"), time.time() - self.t0)
                if a:
                    self.fila.put(a)

    def _enviar(self, txt):
        if self.sim:
            self.sim.comando(txt)
        elif self.ser:
            try:
                self.ser.write((txt + "\n").encode())
            except Exception as ex:
                messagebox.showerror("Erro", str(ex))
        else:
            messagebox.showinfo("Aviso", "Conecte primeiro.")

    def enviar_sp(self):
        try:
            sp = float(self.var_sp.get().replace(",", "."))
        except ValueError:
            messagebox.showwarning("Setpoint", "Digite um número.")
            return
        sp = max(SP_MIN, min(SP_MAX, sp))
        self.var_sp.set("%.1f" % sp)
        self._enviar("SET:%.1f" % sp)

    def enviar_man(self, val=None):
        v = self.var_man.get() if val is None else val
        if val is not None:
            self.var_man.set(val)
            self.lbl_man.config(text="%d %%" % val)
        self._enviar("MAN:%d" % round(v))

    # ---------------- dados ----------------
    def _tick(self):
        novo = False
        try:
            while True:
                a = self.fila.get_nowait()
                if a == "ERRO":
                    self.desconectar()
                    messagebox.showerror("Erro", "Conexão perdida.")
                    break
                self._add(a)
                novo = True
        except queue.Empty:
            pass
        if novo:
            self._redesenhar()
        self.after(300, self._tick)

    def _add(self, a):
        d = self.dados
        for k, val in (("t", a.t), ("ntc", a.t_ntc), ("dht", a.t_dht), ("h", a.h), ("sp", a.sp), ("pwm", a.pwm)):
            d[k].append(val)
        self.v["ntc"].set("--" if a.t_ntc != a.t_ntc else "%.2f °C" % a.t_ntc)
        self.v["dht"].set("--" if a.t_dht != a.t_dht else "%.0f °C" % a.t_dht)
        self.v["h"].set("--" if a.h != a.h else "%.0f %%" % a.h)
        self.v["sp"].set("%.1f °C" % a.sp)
        self.v["pwm"].set("%d %%" % a.pwm)
        self.v["modo"].set(a.modo)
        self.lbl_pwm.config(foreground="#0077b6" if a.pwm > 0 else "black")
        self.v["rntc"].set("--" if a.r_ntc != a.r_ntc else "%.0f Ω" % a.r_ntc)
        self.ultimo = a
        tx = taxa_queda(d["t"], d["ntc"], 60)
        self.v["taxa"].set("--" if tx is None else "%+.2f °C/min" % tx)
        if self.csv_w:
            self.csv_w.writerow([round(a.t, 1), a.t_ntc, a.t_dht, a.h, a.sp, a.pwm, a.modo, a.raw, a.r_ntc, a.r0])
            self.csv_f.flush()

    def _redesenhar(self):
        d = self.dados
        self.g.atualizar(d["t"], d["ntc"], d["dht"], d["h"], d["sp"], d["pwm"], JANELAS[self.var_jan.get()])
        self.canvas.draw_idle()

    def calibrar(self):
        a = self.ultimo
        if not (self.rodando and a):
            messagebox.showinfo("Calibração", "Conecte e espere chegar leitura.")
            return
        if a.pwm > 0:
            if not messagebox.askyesno("Peltier ligado", "O Peltier está ligado, o NTC pode estar mais quente que o ar. Calibrar assim dá erro.\nContinuar mesmo assim?"):
                return
        from tkinter import simpledialog
        sug = a.t_dht if a.t_dht == a.t_dht else 25.0
        ref = simpledialog.askfloat("Calibrar NTC",
                                    "Temperatura REAL no local do NTC (°C).\nIdealmente de um termômetro de referência.\n"
                                    "Se não tiver, o DHT11 serve (erro de ±2 °C).",
                                    initialvalue=sug, minvalue=-10, maxvalue=60, parent=self)
        if ref is None:
            return
        self._enviar("CAL:%.2f" % ref)
        messagebox.showinfo("Calibração enviada",
                            "Feito! O firmware ajustou o R0 do NTC para %.2f °C.\n\n"
                            "Acompanhe: o 'R do NTC' e a temperatura devem ficar coerentes com a referência.\n"
                            "Para guardar de forma permanente, anote o valor R0 que aparece no terminal "
                            "(veja o README) e coloque em R0_NTC no logica.h." % ref)

    def limpar(self):
        for k in self.dados:
            self.dados[k].clear()

    def _toggle_csv(self):
        if self.var_csv.get():
            nome = time.strftime("geladeira_%Y%m%d_%H%M%S.csv")
            self.csv_f = open(nome, "w", newline="", encoding="utf-8")
            self.csv_w = csv.writer(self.csv_f)
            self.csv_w.writerow(["t_s", "T_NTC", "T_DHT", "UMIDADE", "SETPOINT", "PWM", "MODO", "RAW", "R_NTC", "R0"])
            messagebox.showinfo("CSV", "Gravando em " + nome)
        elif self.csv_f:
            self.csv_f.close()
            self.csv_f = self.csv_w = None

    def salvar_png(self):
        f = filedialog.asksaveasfilename(defaultextension=".png", filetypes=[("PNG", "*.png")])
        if f:
            self.g.fig.savefig(f, dpi=150)

    def _fechar(self):
        self.rodando = False
        if self.csv_f:
            self.csv_f.close()
        self.destroy()


if __name__ == "__main__":
    Painel(sim="--sim" in sys.argv).mainloop()
