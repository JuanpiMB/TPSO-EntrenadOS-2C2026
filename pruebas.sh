#!/usr/bin/env bash
# Levanta un módulo para una prueba final de EntrenadOS (repo entrenados-pruebas, carpeta entregas_finales).
#
# Uso:
#   bash pruebas.sh <prueba> <variante> <modulo> [nro_core]
#   bash pruebas.sh ips <IP_PLANIFICADOR> <IP_PLACA> <IP_STORAGE>
#   bash pruebas.sh kill
#   bash pruebas.sh logs <storage|placa|plani|core N>
#   bash pruebas.sh borrar-logs
#   bash pruebas.sh valgrind <prueba> <variante> <modulo> [nro_core]
#
# Ejemplos:
#   bash pruebas.sh 1 fifo storage      # borra el runtime de la prueba y levanta el Storage
#   bash pruebas.sh 1 fifo placa
#   bash pruebas.sh 1 fifo plani
#   bash pruebas.sh 1 fifo core 1
#   bash pruebas.sh 5 a storage-reinicio # levanta el Storage SIN borrar nada (recuperación)
#   bash pruebas.sh 5 a plani-verificar  # Planificador con JOURNAL_VERIFICAR_A.asm
#   bash pruebas.sh 1 fifo reportes      # muestra el archivo de reportes del Logger
#   bash pruebas.sh valgrind 6 unica placa  # igual que siempre, pero corriendo bajo valgrind
#
# Por defecto busca las pruebas en ~/so-deploy/entrenados-pruebas/entregas_finales.
# Se puede cambiar con la variable PRUEBAS=/otra/ruta.

TP="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PRUEBAS="${PRUEBAS:-$HOME/so-deploy/entrenados-pruebas/entregas_finales}"

uso() {
    cat <<'EOF'
Uso:
  bash pruebas.sh <prueba> <variante> <modulo> [nro_core]
  bash pruebas.sh ips <IP_PLANIFICADOR> <IP_PLACA> <IP_STORAGE>
  bash pruebas.sh kill
  bash pruebas.sh logs <storage|placa|plani|core N>
  bash pruebas.sh borrar-logs
  bash pruebas.sh valgrind <prueba> <variante> <modulo> [nro_core]

Pruebas y variantes:
  1  fifo | rr | hrrn          (1 Core)
  2  lru | clockm              (2 Cores)
  3  unica                     (2 Cores)
  4  checkpoints | fs_lleno    (1 Core)
  5  a | b                     (1 Core)
  6  unica                     (4 Cores)

Módulos:
  storage            borra el runtime de la prueba y levanta el Storage (va primero)
  storage-reinicio   levanta el Storage SIN borrar nada (pruebas 4 y 5)
  placa
  plani
  plani-verificar    sólo prueba 5: Planificador con JOURNAL_VERIFICAR_<A|B>.asm
  core <n>
  reportes           muestra runtime/<prueba>/reportes.log (en la VM del Planificador)

Otros:
  ips <IP_PLANIFICADOR> <IP_PLACA> <IP_STORAGE>   cambia las IPs en todas las configs de las pruebas
  kill                                            kill -9 al Storage (prueba 5)
  logs <storage|placa|plani|core N>               muestra el log de ese módulo en esta VM
  borrar-logs                                     borra los .log de los módulos en esta VM
  valgrind <prueba> <variante> <modulo> [n]       levanta el módulo bajo valgrind; el reporte
                                                  queda en valgrind_<modulo>.log (ver con: logs valgrind <modulo>)

Orden de arranque: storage, placa, plani, core.
EOF
    exit 1
}

error() { echo "ERROR: $*" >&2; exit 1; }

VALGRIND=0
if [ "$1" = valgrind ]; then
    command -v valgrind >/dev/null || error "valgrind no está instalado en esta VM (sudo apt install valgrind)"
    VALGRIND=1; shift
fi

[ -d "$PRUEBAS" ] || error "no encuentro las pruebas en $PRUEBAS (¿clonaste entrenados-pruebas dentro de ~/so-deploy?)"

# ---------- Comandos sueltos ----------
case "$1" in
    ips)
        [ $# -eq 4 ] || uso
        cd "$PRUEBAS/escenarios" || exit 1
        for par in "IP_PLANIFICADOR=$2" "IP_PLACA=$3" "IP_STORAGE=$4"; do
            clave="${par%%=*}"; valor="${par#*=}"
            archivos=$(grep -rl --include='*.config' "^${clave}=" .)
            [ -n "$archivos" ] && echo "$archivos" | xargs sed -i "s|^${clave}=.*|${clave}=${valor}|"
            echo "${clave}=${valor} en $(echo "$archivos" | grep -c .) configs"
        done
        exit 0
        ;;
    kill)
        pid=$(pgrep -f '/storage/bin/storage ') || error "no hay ningún Storage corriendo en esta VM"
        kill -9 $pid && echo "kill -9 al Storage (pid $pid)"
        exit 0
        ;;
    logs)
        prefijo=""
        if [ "${2,,}" = valgrind ]; then prefijo="valgrind_"; shift; fi
        case "${2,,}" in
            storage|placa) archivo="$prefijo${2,,}.log" ;;
            plani|planificador) archivo="${prefijo}planificador.log" ;;
            core) [[ "$3" =~ ^[0-9]+$ ]] || error "falta el número de Core: bash pruebas.sh logs core <n>"
                  archivo="${prefijo}core_$3.log" ;;
            *) error "uso: bash pruebas.sh logs [valgrind] <storage|placa|plani|core N>" ;;
        esac
        [ -f "$PRUEBAS/$archivo" ] || error "no existe $PRUEBAS/$archivo (¿ese módulo corrió en esta VM?)"
        echo "===== $PRUEBAS/$archivo ====="
        cat "$PRUEBAS/$archivo"
        exit 0
        ;;
    borrar-logs)
        cd "$PRUEBAS" || exit 1
        rm -fv storage.log placa.log planificador.log core_*.log valgrind_*.log
        exit 0
        ;;
    ""|-h|--help|ayuda)
        uso
        ;;
esac

[ $# -ge 3 ] || uso
PRUEBA="$1"; VARIANTE="${2,,}"; MODULO="${3,,}"; NRO_CORE="$4"

# ---------- Datos de cada prueba ----------
VERIFICAR=""
case "$PRUEBA" in
    1)  ESC=01_planificacion; SCRIPT=PLANIFICACION.asm; CORES=1
        case "$VARIANTE" in
            fifo) CFG=FIFO ;; rr) CFG=RR ;; hrrn) CFG=HRRN ;;
            *) error "la prueba 1 tiene las variantes fifo, rr y hrrn" ;;
        esac
        RT=01_planificacion_$VARIANTE ;;
    2)  ESC=02_memoria; SCRIPT=MEMORIA.asm; CORES=2
        case "$VARIANTE" in
            lru) CFG=LRU; RT=02_memoria_lru ;;
            clockm|clock-m) CFG=CLOCK-M; RT=02_memoria_clockm ;;
            *) error "la prueba 2 tiene las variantes lru y clockm" ;;
        esac ;;
    3)  ESC=03_servicios; SCRIPT=SERVICIOS.asm; CORES=2; CFG=""; RT=03_servicios
        [ "$VARIANTE" = unica ] || error "la prueba 3 tiene una sola variante: unica" ;;
    4)  ESC=04_storage; CORES=1
        case "$VARIANTE" in
            checkpoints) CFG=checkpoints; SCRIPT=ST_ENTRENAR.asm ;;
            fs_lleno|fs-lleno) VARIANTE=fs_lleno; CFG=fs_lleno; SCRIPT=FS_A.asm ;;
            *) error "la prueba 4 tiene las variantes checkpoints y fs_lleno" ;;
        esac
        RT=04_storage_$VARIANTE ;;
    5)  ESC=05_journal; SCRIPT=JOURNAL.asm; CORES=1
        case "$VARIANTE" in
            a|b) CFG=${VARIANTE^^}; RT=05_journal_$VARIANTE; VERIFICAR=JOURNAL_VERIFICAR_${VARIANTE^^}.asm ;;
            *) error "la prueba 5 tiene las variantes a y b" ;;
        esac ;;
    6)  ESC=06_estabilidad; SCRIPT=ESTABILIDAD.asm; CORES=4; CFG=""; RT=06_estabilidad
        [ "$VARIANTE" = unica ] || error "la prueba 6 tiene una sola variante: unica" ;;
    *)  error "prueba inválida: $PRUEBA (van de 1 a 6)" ;;
esac

# Todas las rutas de las configs son relativas a entregas_finales
cd "$PRUEBAS" || exit 1
CONF="$PWD/escenarios/$ESC/configs${CFG:+/$CFG}"
CORE_CONF="$PWD/escenarios/$ESC/configs"
RUNTIME="./runtime/$RT"

correr() {
    local modulo="$1"; shift
    local bin="$TP/$modulo/bin/$modulo"
    [ -x "$bin" ] || error "no existe $bin (¿corriste el deploy?)"
    if [ "$VALGRIND" = 1 ]; then
        local sufijo="$modulo"
        [ "$modulo" = core ] && sufijo="core_$NRO_CORE"
        local log="$PWD/valgrind_$sufijo.log"
        echo "> valgrind $bin $*"
        echo "  Reporte de valgrind en $log (se escribe al cortar el módulo)"
        exec valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes \
            --log-file="$log" "$bin" "$@"
    fi
    echo "> $bin $*"
    exec "$bin" "$@"
}

# ---------- Módulos ----------
case "$MODULO" in
    storage)
        rm -rf "$RUNTIME" && mkdir -p "$RUNTIME/storage"
        echo "Runtime $RUNTIME borrado y recreado"
        correr storage "$CONF/storage.config" ;;
    storage-reinicio)
        [ -d "$RUNTIME/storage" ] || echo "AVISO: no existe $RUNTIME/storage, el Storage arranca vacío"
        mkdir -p "$RUNTIME/storage"
        correr storage "$CONF/storage.config" ;;
    placa)
        mkdir -p "$RUNTIME"   # por si la Placa corre en otra VM que el Storage
        correr placa "$CONF/placa.config" ;;
    plani)
        mkdir -p "$RUNTIME"   # por si el Planificador corre en otra VM que el Storage
        rm -f "$RUNTIME/reportes.log"   # el Logger escribe en modo append
        correr planificador "$CONF/planificador.config" "$SCRIPT" ;;
    plani-verificar)
        [ -n "$VERIFICAR" ] || error "plani-verificar es sólo para la prueba 5"
        mkdir -p "$RUNTIME"
        correr planificador "$CONF/planificador.config" "$VERIFICAR" ;;
    core)
        [[ "$NRO_CORE" =~ ^[0-9]+$ ]] && [ "$NRO_CORE" -ge 1 ] && [ "$NRO_CORE" -le "$CORES" ] \
            || error "la prueba $PRUEBA usa Cores del 1 al $CORES: bash pruebas.sh $PRUEBA $VARIANTE core <n>"
        correr core "$CORE_CONF/core-$NRO_CORE.config" "$NRO_CORE" ;;
    reportes)
        [ -f "$RUNTIME/reportes.log" ] || error "no existe $RUNTIME/reportes.log (¿el Planificador corrió en esta VM?)"
        echo "===== $PWD/${RUNTIME#./}/reportes.log ====="
        cat "$RUNTIME/reportes.log" ;;
    *)
        error "módulo inválido: $MODULO (storage, storage-reinicio, placa, plani, plani-verificar, core <n>, reportes)" ;;
esac
