### Preguntas 1 y 2

Medido con 8 núcleos:

COMANDO                         REAL    USR     SYS
make clean && time make -j1     6.61    6.05    0.54
make clean && time make -j2     3.84    6.62    0.55
make clean && time make -j4     2.75    7.57    0.61
make clean && time make -j8     2.26    9.84    0.71
make clean && time make -j16    2.07    9.58    0.75

A partir de N=4 la mejora empieza a estabilizarse, y a partir de N=8 (los 8 núcleos físicos) ya no supone una mejora importante porque se saturan los núcleos y pesa más la contención en disco y el enlazado final. No se han producido fallos en la compilación en paralelo.

### Pregunta 3
COMANDO                                        REAL    USR     SYS
make clean && time make                        6.56    6.04    0.51

ccache --clear
ccache --zero-stats
make clean && time make CXX="ccache g++"       8.48    7.41    1.03

Al limpiar la caché con ccache, se introduce una sobrecarga adicional (aproximadamente un 29 % más de tiempo real). Esto pasa porque la herramienta debe calcular los hashes de los ficheros fuente y sus cabeceras, comprobar la caché (provocando *cache misses*), compilar y guardar en disco los objetos comprimidos para usarlos más adelante. El beneficio de ccache no se aprecia en la primera ejecución en frío, sino en compilaciones sucesivas e incrementales.

### Pregunta 4
COMANDO                                     REAL USR SYS    
ccache --clear
ccache --zero-stats
make clean && time make CXX="ccache g++" (1ª)   8.48   7.41   1.03
make clean && time make CXX="ccache g++" (2ª)   0.38   0.19   0.19

Estadísticas tras las dos ejecuciones (ccache -s):
Summary:
  Hits:             14 /  28 (50.00 %)
    Direct:         14 /  14 (100.0 %)
    Preprocessed:    0 /  14 (0.00 %)
  Misses:           14 /  28 (50.00 %)
    Direct:         14
    Preprocessed:   14
  Primary storage:
    Cache size (GB): 0.01 / 5.00 (0.14 %)

Como se puede ver, cuando usamos ccache por 2da vez la mejora es considerablemente notoria.
En la primera ejecución se producen todo misses en la caché (0 hits / 14 misses), puesto que el almacén de la caché está vacío; por ello se tienen que compilar los archivos 1 a 1, calcular los hashes y guardar las copias en la caché. Para la segunda ejecución se detecta en modo directo que los hashes no han cambiado y en lugar de misses se producen hits (14 hits / 0 misses nuevos, 50 % acumulado), por lo que se reduce el tiempo drásticamente (de 8.48s a 0.38s; ese tiempo residual se debe al cálculo de hashes y a que ccache no cachea el enlazado final).
