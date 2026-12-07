"""Nucleo do painel: leitura do protocolo, simulador e calculos (sem tkinter, testavel no terminal)."""
import math
import random
from dataclasses import dataclass

NAN = float("nan")
SP_MIN, SP_MAX = 5.0, 30.0       # mesmos limites do firmware
PWM_MAX = 70.0
HISTERESE = 0.5


@dataclass
class Amostra:
    t: float          # segundos (base de tempo da fonte)
    t_ntc: float      # temperatura do NTC (°C), NaN se invalida
    t_dht: float      # temperatura do DHT11 (°C)
    h: float          # umidade relativa (%)
    sp: float         # setpoint (°C)
    pwm: float        # PWM do Peltier (%)
    modo: str         # "AUTO" ou "MANUAL"
    raw: float = NAN      # ADC medio (0..4095) - so firmware novo
    r_ntc: float = NAN    # resistencia do NTC (ohms)
    r0: float = NAN       # R0 usado pelo firmware (ohms)


def _num(txt):
    try:
        v = float(txt)
        return v if math.isfinite(v) else NAN
    except (TypeError, ValueError):
        return NAN


def parse_linha(linha, t):
    """Converte 'T_DHT:..,H_DHT:..,T_NTC:..,SP:..,PWM:..,MODO:..' em Amostra. Retorna None se nao for telemetria."""
    campos = {}
    for par in linha.strip().split(","):
        if ":" in par:
            k, v = par.split(":", 1)
            campos[k.strip().upper()] = v.strip()
    if "T_NTC" not in campos or "PWM" not in campos or "SP" not in campos:
        return None
    t_ntc = _num(campos["T_NTC"])
    if t_ntc <= -90:                      # firmware usa -99 para NTC invalido
        t_ntc = NAN
    pwm = _num(campos["PWM"])
    sp = _num(campos["SP"])
    if math.isnan(pwm) or math.isnan(sp):
        return None
    return Amostra(t=t, t_ntc=t_ntc, t_dht=_num(campos.get("T_DHT")), h=_num(campos.get("H_DHT")),
                   sp=sp, pwm=pwm, modo=campos.get("MODO", "AUTO").upper(),
                   raw=_num(campos.get("RAW")), r_ntc=_num(campos.get("RNTC")), r0=_num(campos.get("R0")))


def taxa_queda(ts, temps, janela_s=60.0):
    """Inclinacao (°C/min) da reta ajustada aos ultimos 'janela_s' segundos. None se poucos pontos."""
    if len(ts) < 3:
        return None
    tf = ts[-1]
    xs, ys = [], []
    for t, y in zip(ts, temps):
        if t >= tf - janela_s and not math.isnan(y):
            xs.append(t)
            ys.append(y)
    if len(xs) < 3 or xs[-1] - xs[0] < 5:
        return None
    mx, my = sum(xs) / len(xs), sum(ys) / len(ys)
    den = sum((x - mx) ** 2 for x in xs)
    if den == 0:
        return None
    return 60.0 * sum((x - mx) * (y - my) for x, y in zip(xs, ys)) / den


def segmentos_ligado(ts, pwms):
    """Lista de (t_inicio, t_fim) em que o Peltier esteve ligado (PWM > 0)."""
    seg, ini = [], None
    for t, p in zip(ts, pwms):
        if p > 0 and ini is None:
            ini = t
        elif p <= 0 and ini is not None:
            seg.append((ini, t))
            ini = None
    if ini is not None and ts:
        seg.append((ini, ts[-1]))
    return seg


class SimuladorGeladeira:
    """Modelo termico simples para testar o painel sem o Pico (mesma logica liga/desliga do firmware)."""

    def __init__(self, t_amb=25.0, sp=18.0, seed=None):
        self.rnd = random.Random(seed)
        self.t_amb = t_amb
        self.sp = sp
        self.modo = "AUTO"
        self.pwm_man = 0.0
        self.ligada = False
        self.temp = t_amb - 1.0
        self.t_dht = self.temp
        self.t = 0.0
        self.a = 0.022      # °C/s de resfriamento com 70 % de PWM
        self.b = 0.0020     # perda para o ambiente (1/s)

    def comando(self, texto):
        texto = texto.strip()
        if texto.startswith(("CAL:", "R0:")):
            return True                  # calibracao: o simulador nao precisa
        try:
            v = float(texto[4:])
        except ValueError:
            return False
        if texto.startswith("SET:"):
            self.sp = max(SP_MIN, min(SP_MAX, v))
            self.modo = "AUTO"
            return True
        if texto.startswith("MAN:"):
            self.pwm_man = max(0.0, min(PWM_MAX, v))
            self.modo = "MANUAL"
            return True
        return False

    def passo(self, dt=1.0):
        n = max(1, int(round(dt)))
        for _ in range(n):
            if self.modo == "AUTO":
                if self.ligada and self.temp <= self.sp:
                    self.ligada = False
                elif (not self.ligada) and self.temp >= self.sp + HISTERESE:
                    self.ligada = True
                pwm = PWM_MAX if self.ligada else 0.0
            else:
                pwm = self.pwm_man
                self.ligada = pwm > 0
            self.temp += -self.a * pwm / PWM_MAX + self.b * (self.t_amb - self.temp)
            self.t_dht += (self.temp - self.t_dht) / 20.0     # DHT11 e mais lento
            self.t += 1.0
        umid = 55.0 + 2.2 * (self.t_amb - self.temp) * 0.5 + self.rnd.uniform(-0.6, 0.6)
        return Amostra(t=self.t,
                       t_ntc=self.temp + self.rnd.uniform(-0.06, 0.06),
                       t_dht=float(round(self.t_dht)),
                       h=float(round(max(20.0, min(95.0, umid)))),
                       sp=self.sp, pwm=pwm, modo=self.modo)
