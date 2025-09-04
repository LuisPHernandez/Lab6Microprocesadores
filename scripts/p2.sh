#!/usr/bin/env bash
set -euo pipefail

# ITEMS se puede pasar como argumento, por defecto 200000
ITEMS="${1:-200000}"

# Rutas
SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
BIN_DIR="${SCRIPT_DIR}/../bin"
DATA_DIR="${SCRIPT_DIR}/../data"
OUT_FILE="${DATA_DIR}/res_p2.csv"

SPSC_BIN="${BIN_DIR}/p2_ring_spsc"
SPMC_BIN="${BIN_DIR}/p2_ring_spmc"

# Verificaciones
[[ -x "$SPSC_BIN" ]] || { echo "No se encontró ejecutable: $SPSC_BIN"; exit 1; }
[[ -x "$SPMC_BIN" ]] || { echo "No se encontró ejecutable: $SPMC_BIN"; exit 1; }
mkdir -p "$DATA_DIR"

# Limpia el archivo de salida (sin encabezado)
: > "$OUT_FILE"

# Función para extraer números de la línea de salida del binario
# Devuelve "=" si no encuentra el valor (para mantener el formato pedido).
extract() {
  local key="$1" line="$2" pat num
  case "$key" in
    produced) pat='s/.*produced[[:space:]]*=[[:space:]]*\([0-9]\+\).*/\1/p' ;;
    consumed) pat='s/.*consumed[[:space:]]*=[[:space:]]*\([0-9]\+\).*/\1/p' ;;
    time)     pat='s/.*time[[:space:]]*=[[:space:]]*\([0-9.]\+\)s.*/\1/p' ;;
    rate)     pat='s/.*rate[[:space:]]*=[[:space:]]*\([0-9.]\+\).*/\1/p' ;;
    *) echo "="; return 0 ;;
  esac
  num="$(printf '%s\n' "$line" | sed -n "$pat" || true)"
  [[ -n "$num" ]] && echo "$num" || echo "="
}

# --- SPSC (5 repeticiones) ---
for i in {1..5}; do
  line="$("$SPSC_BIN" "$ITEMS")"
  prod="$(extract produced "$line")"
  cons="$(extract consumed "$line")"
  tim="$(extract time     "$line")"
  rat="$(extract rate     "$line")"
  echo "SPSC,1,${prod},${cons},${tim},${rat}" >> "$OUT_FILE"
done

# --- SPMC (2,4,6,8 consumidores; 5 repeticiones cada uno) ---
for C in 2 4 6 8; do
  for i in {1..5}; do
    line="$("$SPMC_BIN" "$C" "$ITEMS")"
    prod="$(extract produced "$line")"
    cons="$(extract consumed "$line")"
    tim="$(extract time     "$line")"
    rat="$(extract rate     "$line")"
    echo "SPMC,${C},${prod},${cons},${tim},${rat}" >> "$OUT_FILE"
  done
done

echo "CSV generado en: $OUT_FILE"