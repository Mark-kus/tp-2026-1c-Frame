#!/bin/bash
# Corta todos los módulos del TP levantados en esta máquina.
pkill -f 'bin/kernel_scheduler' 2>/dev/null
pkill -f 'bin/kernel_memory'    2>/dev/null
pkill -f 'bin/memory_stick'     2>/dev/null
pkill -f 'bin/swap'             2>/dev/null
pkill -f 'bin/cpu'              2>/dev/null
pkill -f 'bin/io'               2>/dev/null
sleep 0.5
echo "Módulos cortados."
