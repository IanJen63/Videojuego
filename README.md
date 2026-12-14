# Videojuego
Proyecto final de Programación II &amp; Estructuras de datos II
Videojuego - Proyecto Final

Descripción

Videojuego desarrollado en C++ utilizando la biblioteca SFML para la interfaz gráfica, imágenes y elementos visuales.

El proyecto implementa estructuras de datos y programación orientada a objetos para administrar los niveles, objetos, notas y puntuaciones del videojuego.

Requisitos

Windows.

MSYS2 instalado.

Entorno UCRT64 de MSYS2.

Compilador GCC (g++).

Biblioteca SFML version 3.0.2-3.

Soporte para C++17.

Estructura del proyecto

Videojuego/
│
├── PROYECTOFINAL.cpp
├── README.md
├── .gitignore
│
├── assets/
│   ├── Imagenes y recursos gráficos
│   └── Fuentes
│
└── output/
    └── Archivos generados durante la ejecución

Compilación

Abrir Visual Studio Code.

Abrir una terminal PowerShell.

Ubicarse en la carpeta del proyecto:

cd C:\Users\ianje\Documents\Videojuego

Agregar la ruta de los ejecutables de UCRT64:

$env:Path = "C:\msys64\ucrt64\bin;" + $env:Path

Compilar el código fuente:

g++ -std=c++17 PROYECTOFINAL.cpp -o nave.exe -lsfml-graphics -lsfml-window -lsfml-system

(Los comandos se ejecutaron desde la terminal integrada de Visual Estudio Code).

Ejecución

Después de compilar correctamente, ejecutar el videojuego con:

.\nave.exe

Recursos del videojuego

Las imágenes, fondos, personajes y demás recursos gráficos se encuentran dentro de la carpeta assets/.

Es necesario conservar esta carpeta y su estructura para que el videojuego pueda cargar correctamente sus recursos.