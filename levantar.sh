#!/bin/bash
# Levanta todo el sistema en esta máquina, en el orden de dependencias del enunciado.
#
#   ./levantar.sh <script_inicial.prc> [tamaños de los memory sticks...]
#
# Ejemplos:
#   ./levantar.sh PLANI_PRE_0.prc 256          -> Prueba Base
#   ./levantar.sh PLANI_MEM.prc 16 32 64 128   -> Prueba Memoria (4 sticks)
#
# Los logs quedan en ./logs/. Para cortar todo: ./bajar.sh
#
# Para correr DISTRIBUIDO no se usa este script tal cual: se levanta cada módulo en su
# máquina y se apuntan las IPs en los .config (IP_KERNEL_MEMORY / IP_KERNEL_SCHEDULER).
# Los sticks NO necesitan configurarse en la CPU: Kernel Memory le informa dónde están.

set -u
cd "$(dirname "$0")"

SCRIPT_INICIAL="${1:-PLANI_PRE_0.prc}"
shift 2>/dev/null || true
TAMANIOS=("${@:-256}")

mkdir -p logs
rm -f logs/*.out
# Los módulos abren su .log en modo append: si no se borran, cada corrida queda mezclada
# con las anteriores y es imposible leer los resultados de una prueba.
rm -f ./*/*.log

# Espera a que el módulo anterior esté escuchando antes de seguir.
#
# Se consulta la tabla de sockets en vez de abrir una conexión de prueba: conectarse y
# cortar hace que el módulo lea un handshake vacío y loguee un "rol desconocido", que
# después ensucia la lectura de los logs.
esperar_puerto() {
    # Bajo valgrind el arranque de cada módulo es MUCHO más lento, así que se espera más.
    local intentos=50
    [ -n "${VG:-}" ] && intentos=400

    for _ in $(seq 1 $intentos); do
        ss -ltn 2>/dev/null | grep -q ":$1 " && return 0
        sleep 0.1
    done
    echo "  !! nadie escucha en el puerto $1"
    return 1
}

# Con VALGRIND=1 cada módulo corre bajo valgrind y deja su reporte en logs/<nombre>.vg
# Ej: VALGRIND=1 ./levantar.sh PLANI_PRE_0.prc 256
VG=""
if [ "${VALGRIND:-0}" = "1" ]; then
    VG="valgrind --leak-check=full --show-leak-kinds=definite,indirect --errors-for-leak-kinds=definite --track-origins=yes --trace-children=no"
    echo "(corriendo bajo valgrind: todo va a ir bastante más lento)"
fi

lanzar() { # nombre, comando...
    local nombre=$1; shift
    if [ -n "$VG" ]; then
        $VG --log-file="logs/$nombre.vg" "$@" > "logs/$nombre.out" 2>&1 &
    else
        "$@" > "logs/$nombre.out" 2>&1 &
    fi
    echo "  $nombre (pid $!)"
}

echo "== Kernel Memory =="
lanzar kernel_memory ./kernel_memory/bin/kernel_memory ./kernel_memory/KernelMemory.config
esperar_puerto 35123 || exit 1

echo "== SWAP =="
lanzar swap ./swap/bin/swap ./swap/swap.config
sleep 0.3

echo "== Memory Sticks =="
i=1
for tam in "${TAMANIOS[@]}"; do
    cfg="./memory_stick/MemoryStick_$i.config"
    [ -f "$cfg" ] || { echo "  !! falta $cfg"; exit 1; }
    lanzar "memory_stick_$i" ./memory_stick/bin/memory_stick "$cfg" "$tam"
    puerto=$(grep -oP 'PORT_MEMORY_STICK=\K[0-9]+' "$cfg")
    esperar_puerto "$puerto" || exit 1
    i=$((i + 1))
done

echo "== Kernel Scheduler =="
lanzar kernel_scheduler ./kernel_scheduler/bin/kernel_scheduler \
    ./kernel_scheduler/KernelScheduler.config "$SCRIPT_INICIAL"
esperar_puerto 35223 || exit 1
esperar_puerto 35224 || exit 1

echo "== Módulos IO =="
for tipo in SLEEP STDIN STDOUT; do
    lanzar "io_$tipo" ./io/bin/io ./io/io.config "$tipo"
    sleep 0.2
done

echo "== CPU =="
lanzar cpu_1 ./cpu/bin/cpu ./cpu/cpu.config 1

echo
echo "Todo levantado. Logs en ./logs/  (los .log de cada módulo salen en su carpeta)"
echo "Para cortar: ./bajar.sh"
