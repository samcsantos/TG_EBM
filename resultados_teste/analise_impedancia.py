#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
analise_impedancia.py - Análise de medições do medidor de impedância AD5933 + STM32

Entrada : arquivo de texto/CSV capturado da serial USB. Cada linha de dados tem 6 colunas
          (formato do firmware):  real, imag, v, i, mag, phase
          real/imag/mag em ohm (já CALIBRADOS pelo firmware), phase em graus,
          v em V rms (valor NOMINAL da faixa), i em mA (calculada = v/|Z|).
          Linhas que não tenham 6 números separados por vírgula (banner, "STATE: ...",
          "[MEAS RAW] ...", "# real,imag,...") são ignoradas automaticamente.

Calcula  : impedância teórica (R, C ou RC série), módulo e fase; média, desvio-padrão
           amostral e incerteza Tipo A (s/raiz(n)); incerteza Tipo B das tolerâncias
           (distribuição retangular, a/raiz(3)); propagação para |Z_RC|; desvio relativo
           E_rel; incerteza combinada e expandida U = k*u_c; comparação opcional com
           um instrumento de referência (1 kHz e 10 kHz).

Requisitos: Python 3.8+ e mais nada (somente biblioteca padrão).

Exemplo:
  python3 analise_impedancia.py medicao.csv --tipo RC --freq 10k --R 1k --C 100n \
          --tol-r 1 --tol-c 10 --rcal 10k --tol-rcal 1 --range 1000
"""

import argparse
import csv
import math
import os
import statistics
import sys

SQRT3 = math.sqrt(3.0)

# ROUT típico por faixa de excitação (mVpp -> ohm). Mesma tabela do firmware / datasheet
# (valores TÍPICOS; variam de CI para CI).
ROUT_TIPICO = {200: 600.0, 400: 1000.0, 1000: 2400.0, 2000: 200.0}

_PREFIXOS = {"p": 1e-12, "n": 1e-9, "u": 1e-6, "µ": 1e-6, "m": 1e-3,
             "k": 1e3, "M": 1e6, "G": 1e9}


# --------------------------------------------------------------------------- #
# Utilidades
# --------------------------------------------------------------------------- #
def valor_si(txt):
    """Converte '1k', '100n', '4.7u', '1e-7', '10000' em float."""
    s = str(txt).strip().replace(",", ".")
    try:
        if s and s[-1] in _PREFIXOS:
            return float(s[:-1]) * _PREFIXOS[s[-1]]
        return float(s)
    except ValueError:
        raise argparse.ArgumentTypeError(
            "valor inválido: '%s' (ex.: 1000, 1k, 100n, 4.7u, 1e-7)" % txt)


def g(x, nd=6):
    """Formata número para o relatório."""
    return "-" if x is None else "{:.{}g}".format(x, nd)


def v(x):
    """Formata número para o CSV-resumo (vazio se None)."""
    return "" if x is None else "{:.8g}".format(x)


def argumentos():
    p = argparse.ArgumentParser(
        description="Calcula desvio, repetibilidade e incertezas de medições do AD5933 "
                    "a partir do CSV enviado pelo firmware STM32.",
        allow_abbrev=False)
    p.add_argument("csv", help="arquivo capturado da serial (linhas 'real,imag,v,i,mag,phase')")
    p.add_argument("--tipo", required=True, type=str.upper, choices=["R", "C", "RC"],
                   help="componente ensaiado: R, C ou RC (série)")
    p.add_argument("--freq", required=True, type=valor_si,
                   help="frequência de excitação em Hz (ex.: 1k, 10k, 50k, 100k)")
    p.add_argument("--R", type=valor_si, help="resistência nominal em ohm (ex.: 1k, 4.7k)")
    p.add_argument("--C", type=valor_si, help="capacitância nominal em F (ex.: 100n, 10u)")
    p.add_argument("--tol-r", type=float, help="tolerância do resistor, em %% (ex.: 1)")
    p.add_argument("--tol-c", type=float, help="tolerância do capacitor, em %% (ex.: 10)")
    p.add_argument("--rcal", type=valor_si,
                   help="resistor de calibração (ohm) usado no firmware (opcional)")
    p.add_argument("--tol-rcal", type=float,
                   help="tolerância do Rcal em %% (inclui a contribuição do Rcal na incerteza)")
    p.add_argument("--range", type=int, choices=[200, 400, 1000, 2000],
                   help="faixa de excitação usada (mVpp); serve para estimar ROUT")
    p.add_argument("--u-freq", type=float, default=0.0,
                   help="incerteza-padrão RELATIVA da frequência, em %% (padrão 0, como no texto)")
    p.add_argument("--ref-mag", type=valor_si,
                   help="módulo medido pelo instrumento de referência (ohm), se houver")
    p.add_argument("--ref-fase", type=float,
                   help="fase medida pelo instrumento de referência (graus), se houver")
    p.add_argument("--k", type=float, default=2.0, help="fator de abrangência (padrão 2)")
    p.add_argument("--descartar", type=int, default=0,
                   help="descartar as N primeiras amostras válidas (padrão 0)")
    p.add_argument("--resumo", help="CSV de resumo onde esta análise será acrescentada")
    a = p.parse_args()

    if a.freq <= 0:
        p.error("--freq deve ser > 0")
    if a.tipo in ("R", "RC"):
        if a.R is None or a.tol_r is None:
            p.error("--tipo %s exige --R e --tol-r" % a.tipo)
        if a.R <= 0 or a.tol_r < 0:
            p.error("--R deve ser > 0 e --tol-r >= 0")
    if a.tipo in ("C", "RC"):
        if a.C is None or a.tol_c is None:
            p.error("--tipo %s exige --C e --tol-c" % a.tipo)
        if a.C <= 0 or a.tol_c < 0:
            p.error("--C deve ser > 0 e --tol-c >= 0")
    if a.tol_rcal is not None:
        if a.rcal is None:
            p.error("--tol-rcal exige --rcal")
        if a.rcal <= 0 or a.tol_rcal < 0:
            p.error("--rcal deve ser > 0 e --tol-rcal >= 0")
    if a.k <= 0 or a.u_freq < 0 or a.descartar < 0:
        p.error("--k deve ser > 0; --u-freq e --descartar devem ser >= 0")

    # percentuais -> frações
    a.tol_r = None if a.tol_r is None else a.tol_r / 100.0
    a.tol_c = None if a.tol_c is None else a.tol_c / 100.0
    a.tol_rcal = None if a.tol_rcal is None else a.tol_rcal / 100.0
    a.u_freq = a.u_freq / 100.0
    return a


# --------------------------------------------------------------------------- #
# Leitura do CSV
# --------------------------------------------------------------------------- #
def ler_csv(caminho):
    """Retorna (lista de tuplas de 6 floats, nº de linhas de texto ignoradas)."""
    dados = []
    ignoradas = 0
    with open(caminho, "r", encoding="utf-8-sig", errors="replace") as f:
        for linha in f:
            l = linha.strip()
            if not l or l.startswith("#"):
                continue
            partes = [x.strip() for x in l.split(",")]
            if len(partes) != 6:
                ignoradas += 1
                continue
            try:
                vals = tuple(float(x) for x in partes)
            except ValueError:
                ignoradas += 1
                continue
            if not all(math.isfinite(x) for x in vals):
                ignoradas += 1
                continue
            dados.append(vals)
    return dados, ignoradas


# --------------------------------------------------------------------------- #
# Estatística (Tipo A)
# --------------------------------------------------------------------------- #
def estat(x):
    n = len(x)
    media = statistics.fmean(x)
    s = statistics.stdev(x)            # desvio-padrão amostral (n-1)
    return media, s, s / math.sqrt(n)  # média, s, u_A


# --------------------------------------------------------------------------- #
# Valores teóricos e incerteza Tipo B (tolerâncias)
# --------------------------------------------------------------------------- #
def teorico(tipo, f, R, C, tol_r, tol_c, u_f_rel):
    Re, uR = 0.0, 0.0
    Xc, uXc = 0.0, 0.0
    if tipo in ("R", "RC"):
        Re = R
        uR = tol_r * R / SQRT3                       # u = a/raiz(3)
    if tipo in ("C", "RC"):
        Xc = 1.0 / (2.0 * math.pi * f * C)
        uC = tol_c * C / SQRT3
        # u(Xc) = (Xc/C)*u(C); se informada, soma-se a incerteza relativa da frequência
        uXc = math.sqrt((Xc / C * uC) ** 2 + (Xc * u_f_rel) ** 2)
    mag = math.hypot(Re, Xc)
    fase = -math.degrees(math.atan2(Xc, Re)) + 0.0   # +0.0 evita "-0"
    u_mag = math.sqrt((Re / mag * uR) ** 2 + (Xc / mag * uXc) ** 2)
    # fase = -atan(Xc/R): dfase/dR = Xc/|Z|^2 ; dfase/dXc = -R/|Z|^2
    u_fase = math.degrees(math.sqrt((Xc * uR) ** 2 + (Re * uXc) ** 2)) / mag ** 2
    return {"Re": Re, "Xc": Xc, "mag": mag, "fase": fase, "u_mag": u_mag, "u_fase": u_fase}


# --------------------------------------------------------------------------- #
# Programa principal
# --------------------------------------------------------------------------- #
def main():
    a = argumentos()

    try:
        dados, ignoradas = ler_csv(a.csv)
    except OSError as e:
        sys.exit("Erro ao abrir '%s': %s" % (a.csv, e))

    total_validas = len(dados)
    dados = dados[a.descartar:]
    n = len(dados)
    if n < 2:
        sys.exit("Erro: %d amostra(s) utilizável(is) (válidas no arquivo: %d). "
                 "São necessárias pelo menos 2 para calcular desvio-padrão."
                 % (n, total_validas))

    re_ = [d[0] for d in dados]
    im_ = [d[1] for d in dados]
    mag_log = [d[4] for d in dados]
    fase_log = [d[5] for d in dados]

    zmod = [math.hypot(x, y) for x, y in zip(re_, im_)]
    zfase = [math.degrees(math.atan2(y, x)) for x, y in zip(re_, im_)]

    # Consistência entre real/imag e as colunas mag/phase gravadas pelo firmware
    n_incons = 0
    for zm, zf, ml, fl in zip(zmod, zfase, mag_log, fase_log):
        tol_m = 0.02 + 1e-4 * zm
        d_f = (zf - fl + 180.0) % 360.0 - 180.0
        tol_f = 0.02 + math.degrees(0.01 / max(zm, 1e-9))
        if abs(zm - ml) > tol_m or abs(d_f) > tol_f:
            n_incons += 1

    z_med, z_s, z_uA = estat(zmod)
    f_med, f_s, f_uA = estat(zfase)

    t = teorico(a.tipo, a.freq, a.R, a.C, a.tol_r, a.tol_c, a.u_freq)

    # Contribuição do Rcal (Tipo B, 1ª ordem): Z = (Rcal+ROUT)*X - ROUT  =>  dZ/dRcal ~ |Z+ROUT|/(Rcal+ROUT)
    u_rcal = None
    rout = 0.0
    if a.tol_rcal is not None:
        rout = ROUT_TIPICO.get(a.range, 0.0) if a.range else 0.0
        sens = math.hypot(statistics.fmean(re_) + rout, statistics.fmean(im_)) / (a.rcal + rout)
        u_rcal = sens * a.tol_rcal * a.rcal / SQRT3

    # Desvio e incertezas (módulo)
    delta = z_med - t["mag"]
    e_rel = abs(delta) / t["mag"] * 100.0
    uc_exp = math.sqrt(z_uA ** 2 + (u_rcal or 0.0) ** 2)
    U_exp = a.k * uc_exp
    uc_comp = math.sqrt(uc_exp ** 2 + t["u_mag"] ** 2)
    U_comp = a.k * uc_comp
    compat_mod = abs(delta) <= U_comp

    # Fase
    d_fase = f_med - t["fase"]
    U_fase = a.k * math.sqrt(f_uA ** 2 + t["u_fase"] ** 2)
    compat_fase = abs(d_fase) <= U_fase

    # Referência (opcional)
    e_ref = d_fase_ref = None
    if a.ref_mag is not None and a.ref_mag > 0:
        e_ref = abs(z_med - a.ref_mag) / a.ref_mag * 100.0
    if a.ref_fase is not None:
        d_fase_ref = f_med - a.ref_fase

    # ------------------------------ relatório ------------------------------ #
    print("=" * 68)
    print("Arquivo            : %s" % os.path.basename(a.csv))
    print("Componente / f     : %s  @ %s Hz" % (a.tipo, g(a.freq)))
    print("Amostras utilizadas: %d  (válidas no arquivo: %d; descartadas: %d; "
          "linhas de texto ignoradas: %d)" % (n, total_validas, a.descartar, ignoradas))
    if n_incons:
        print("AVISO: %d amostra(s) com mag/phase do firmware diferentes do recalculado a partir "
              "de real/imag." % n_incons)
    print("-" * 68)
    print("MÓDULO |Z| (ohm) - medido")
    print("  média Z_med .............. %s" % g(z_med))
    print("  desvio-padrão s .......... %s   (%s %% da média)" % (g(z_s), g(z_s / z_med * 100 if z_med else 0, 3)))
    print("  u_A = s/sqrt(n) .......... %s" % g(z_uA))
    print("  mín / máx ................ %s / %s" % (g(min(zmod)), g(max(zmod))))
    print("MÓDULO |Z| (ohm) - teórico")
    print("  |Z_teo| .................. %s" % g(t["mag"]))
    print("  u(|Z_teo|) tolerâncias ... %s" % g(t["u_mag"]))
    if a.rcal is not None:
        print("  |Z_teo| / Rcal ........... %s" % g(t["mag"] / a.rcal, 4))
    print("COMPARAÇÃO")
    print("  desvio (med - teo) ....... %s ohm" % g(delta))
    print("  E_rel .................... %s %%" % g(e_rel, 4))
    print("  u_B(Rcal) ................ %s" % ("não incluída" if u_rcal is None else g(u_rcal)))
    print("  u_c experimental ......... %s   -> U (k=%s) = %s" % (g(uc_exp), g(a.k, 3), g(U_exp)))
    print("  u_c comparação (+teórico). %s   -> U (k=%s) = %s" % (g(uc_comp), g(a.k, 3), g(U_comp)))
    print("  |desvio| <= U(comparação)? %s" % ("SIM" if compat_mod else "NÃO"))
    if e_ref is not None:
        print("  E_rel vs referência ...... %s %%  (ref = %s ohm)" % (g(e_ref, 4), g(a.ref_mag)))
    print("-" * 68)
    print("FASE (graus)")
    print("  média / s / u_A .......... %s / %s / %s" % (g(f_med), g(f_s), g(f_uA)))
    print("  fase teórica ............. %s   (u = %s)" % (g(t["fase"]), g(t["u_fase"])))
    print("  desvio (med - teo) ....... %s   -> U (k=%s) = %s" % (g(d_fase), g(a.k, 3), g(U_fase)))
    print("  |desvio| <= U? ........... %s" % ("SIM" if compat_fase else "NÃO"))
    if d_fase_ref is not None:
        print("  desvio vs referência ..... %s graus" % g(d_fase_ref))
    print("-" * 68)
    print("LIMITAÇÕES DESTA ANÁLISE")
    if u_rcal is None:
        print("  * Rcal não informado: u_A cobre só ruído aleatório; o erro da calibração é "
              "o mesmo em todas as amostras e NÃO diminui com n.")
    elif not a.range:
        print("  * --range não informado: ROUT assumido 0; a sensibilidade ao Rcal pode estar subestimada.")
    if a.tipo in ("C", "RC") and a.u_freq == 0.0:
        print("  * Incerteza da frequência desprezada. Com o oscilador interno do AD5933 isso pode "
              "não valer (datasheet, Fig. 15: sigma ~ 0,5 % a 25 C).")
    print("  * Incerteza de fase: só Tipo A + tolerâncias; erro sistemático de fase do AD5933 não incluído.")
    print("  * Valores de v e i do CSV não são usados (v é nominal; i é calculada a partir dele).")
    print("=" * 68)

    # ------------------------------- resumo -------------------------------- #
    if a.resumo:
        linha = {
            "arquivo": os.path.basename(a.csv), "tipo": a.tipo, "freq_hz": v(a.freq),
            "R_ohm": v(a.R), "C_F": v(a.C), "n": n,
            "Z_med_ohm": v(z_med), "s_ohm": v(z_s), "uA_ohm": v(z_uA),
            "Z_teo_ohm": v(t["mag"]), "desvio_ohm": v(delta), "E_rel_pct": v(e_rel),
            "u_teo_ohm": v(t["u_mag"]), "u_rcal_ohm": v(u_rcal),
            "uc_exp_ohm": v(uc_exp), "U_exp_ohm": v(U_exp),
            "uc_comp_ohm": v(uc_comp), "U_comp_ohm": v(U_comp), "k": v(a.k),
            "compativel_mod": "SIM" if compat_mod else "NAO",
            "fase_med_deg": v(f_med), "s_fase_deg": v(f_s), "uA_fase_deg": v(f_uA),
            "fase_teo_deg": v(t["fase"]), "desvio_fase_deg": v(d_fase),
            "U_comp_fase_deg": v(U_fase), "compativel_fase": "SIM" if compat_fase else "NAO",
            "ref_mag_ohm": v(a.ref_mag), "E_rel_ref_pct": v(e_ref),
            "ref_fase_deg": v(a.ref_fase), "desvio_fase_ref_deg": v(d_fase_ref),
        }
        novo = (not os.path.exists(a.resumo)) or os.path.getsize(a.resumo) == 0
        with open(a.resumo, "a", newline="", encoding="utf-8") as f:
            w = csv.DictWriter(f, fieldnames=list(linha.keys()))
            if novo:
                w.writeheader()
            w.writerow(linha)
        print("Resumo acrescentado em: %s" % a.resumo)


if __name__ == "__main__":
    main()
