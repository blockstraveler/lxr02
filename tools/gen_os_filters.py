#!/usr/bin/env python3
# Designs the decimation filters used by engine/host/host_os.c (needs numpy + scipy).
# Usage: python3 tools/gen_os_filters.py > engine/host/host_os_coefs.inc
import numpy as np
from scipy import signal
fs0=44140.0
out=[]
for N in (2,4):
    o,wn=signal.ellipord(19500,fs0-19500,0.02,96,fs=fs0*N)
    sos=signal.ellip(o,0.02,96,wn,output='sos',fs=fs0*N)
    out.append("/* %dx: elliptic order %d, passband 0-19.5 kHz (0.02 dB ripple), >=96 dB from %.0f Hz. */"%(N,o,fs0-19500))
    out.append("static const double host_os_sos%d[%d][5] = {"%(N,len(sos)))
    for s in sos: out.append("\t{%s},"%", ".join("%.17g"%v for v in (s[0],s[1],s[2],s[4],s[5])))
    out.append("};")
print("\n".join(out))
