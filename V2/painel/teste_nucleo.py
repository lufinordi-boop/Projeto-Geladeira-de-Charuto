import math, matplotlib
matplotlib.use("Agg")
from nucleo import *
from graficos import Graficos
a = parse_linha("T_DHT:24.0,H_DHT:55.0,T_NTC:23.45,SP:18.0,PWM:70,MODO:AUTO", 1.0)
assert a and a.t_ntc == 23.45 and a.pwm == 70 and a.modo == "AUTO"
assert math.isnan(parse_linha("T_DHT:24,H_DHT:55,T_NTC:-99.0,SP:18,PWM:0,MODO:AUTO", 0).t_ntc)
assert parse_linha("lixo", 0) is None and parse_linha("", 0) is None
s = SimuladorGeladeira(t_amb=26, sp=18, seed=1)
assert s.comando("SET:20") and s.sp == 20 and not s.comando("SET:abc")
s.comando("SET:18")
L = [s.passo(1) for _ in range(1800)]
ts = [x.t for x in L]; tn = [x.t_ntc for x in L]; pw = [x.pwm for x in L]
assert min(tn) < 18.2, min(tn)
assert max(tn[600:]) < 18.8, max(tn[600:])        # regulou perto do SP
print("T min/max apos 10min:", round(min(tn[600:]),2), round(max(tn[600:]),2))
print("segmentos ligado:", len(segmentos_ligado(ts, pw)))
print("taxa queda (primeiro minuto):", round(taxa_queda(ts[:60], tn[:60], 60), 2), "C/min")
s.comando("MAN:40"); assert s.passo().pwm == 40
g = Graficos()
g.atualizar(ts, tn, [x.t_dht for x in L], [x.h for x in L], [x.sp for x in L], pw, 900)
g.fig.savefig("/tmp/painel_teste.png", dpi=80)
print("OK")
