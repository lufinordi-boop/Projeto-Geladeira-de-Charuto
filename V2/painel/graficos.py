"""Graficos em tempo real (matplotlib). Independente do tkinter para poder ser testado."""
import math
from matplotlib.figure import Figure
from matplotlib.patches import Patch
from nucleo import segmentos_ligado

COR_NTC, COR_DHT, COR_SP, COR_H, COR_PWM = "#d62728", "#1f77b4", "#2ca02c", "#9467bd", "#ff7f0e"


class Graficos:
    def __init__(self):
        self.fig = Figure(figsize=(9, 7), dpi=100, constrained_layout=True)
        self.ax_t, self.ax_h, self.ax_p = self.fig.subplots(3, 1, sharex=True, gridspec_kw={"height_ratios": [3, 1.4, 1.4]})
        self.l_ntc, = self.ax_t.plot([], [], color=COR_NTC, lw=1.8, label="Temperatura NTC (controle)")
        self.l_dht, = self.ax_t.plot([], [], color=COR_DHT, lw=1.2, label="Temperatura DHT11")
        self.l_sp, = self.ax_t.plot([], [], color=COR_SP, lw=1.5, ls="--", label="Setpoint")
        self.l_h, = self.ax_h.plot([], [], color=COR_H, lw=1.5)
        self.l_p, = self.ax_p.plot([], [], color=COR_PWM, lw=1.6, drawstyle="steps-post")
        self.ax_t.set_ylabel("Temperatura (°C)")
        self.ax_h.set_ylabel("Umidade (%)")
        self.ax_p.set_ylabel("Peltier PWM (%)")
        self.ax_p.set_ylim(-3, 78)
        self.ax_p.axhline(70, color="gray", lw=0.8, ls=":")
        for ax in (self.ax_t, self.ax_h, self.ax_p):
            ax.grid(True, alpha=0.3)
        self.ax_t.set_title("Geladeira de charutos - monitoramento em tempo real")
        self._spans = []
        self._legenda = None

    def atualizar(self, ts, tntc, tdht, hum, sp, pwm, janela_s=None):
        """ts em segundos (qualquer origem). janela_s=None mostra tudo."""
        if not ts:
            return
        tf = ts[-1]
        if janela_s is None:
            t0 = ts[0]
            span = max(tf - t0, 30.0)
        else:
            t0 = tf - janela_s
            span = janela_s
        div, unid = (60.0, "min") if span >= 300 else (1.0, "s")
        idx = [i for i, t in enumerate(ts) if t >= t0]
        x = [(ts[i] - tf) / div for i in idx]
        g = lambda v: [v[i] for i in idx]
        self.l_ntc.set_data(x, g(tntc))
        self.l_dht.set_data(x, g(tdht))
        self.l_sp.set_data(x, g(sp))
        self.l_h.set_data(x, g(hum))
        self.l_p.set_data(x, g(pwm))
        xmin = -span / div
        self.ax_p.set_xlim(xmin, 0)
        self.ax_p.set_xlabel("Tempo (%s) - 0 = agora" % unid)
        self._ylim(self.ax_t, g(tntc) + g(tdht) + g(sp), 1.0, 0.8)
        self._ylim(self.ax_h, g(hum), 3.0, 5.0)
        for s in self._spans:
            s.remove()
        self._spans = []
        for a, b in segmentos_ligado([ts[i] for i in idx], [pwm[i] for i in idx]):
            for ax in (self.ax_t, self.ax_p):
                self._spans.append(ax.axvspan((a - tf) / div, (b - tf) / div, color="#8ecae6", alpha=0.35, lw=0))
        if self._legenda is None:
            h, _ = self.ax_t.get_legend_handles_labels()
            self._legenda = self.ax_t.legend(handles=h + [Patch(color="#8ecae6", alpha=0.5, label="Peltier ligado")],
                                             loc="upper left", fontsize=8, ncol=2)

    @staticmethod
    def _ylim(ax, vals, pad, minspan):
        v = [x for x in vals if not math.isnan(x)]
        if not v:
            return
        lo, hi = min(v) - pad, max(v) + pad
        if hi - lo < minspan * 2:
            c = (hi + lo) / 2
            lo, hi = c - minspan, c + minspan
        ax.set_ylim(lo, hi)
