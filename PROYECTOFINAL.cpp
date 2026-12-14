#include <functional>
#include <iostream>
#include <map>
#include <queue>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

using Mapa = std::vector<std::string>;
const int SALIDA = 10;

// Simbolos del mapa:
// # pared   . paso   % pared falsa   N nota   K llave   Y enemigo
// 1-9 puerta hacia ese nivel   X salida de la nave
struct Pos {
    int f, c;
    bool operator==(const Pos& o) const { return f == o.f && c == o.c; }
};

// Grafo de niveles con lista de adyacencia
class Grafo {
    std::map<int, std::set<int>> ady;
public:
    void conectar(int a, int b) { ady[a].insert(b); ady[b].insert(a); }
    bool conectados(int a, int b) const {
        auto it = ady.find(a);
        return it != ady.end() && it->second.count(b) > 0;
    }
};

class Enemigo {
    Pos pos;
    int dir = 1;  // patrulla horizontal
public:
    Enemigo(Pos p) : pos(p) {}
    Pos getPos() const { return pos; }
    void patrullar(const Mapa& m) {
        if (m[pos.f][pos.c + dir] != '.') dir = -dir;
        if (m[pos.f][pos.c + dir] == '.') pos.c += dir;
    }
};

class Jugador {
public:
    Pos pos{1, 1};
    // Tabla hash con las llaves recogidas (se guarda el numero del nivel)
    std::unordered_set<int> llaves;
};

class Nivel {
public:
    Mapa mapa;
    std::vector<Enemigo> enemigos;

    Nivel() = default;
    Nivel(Mapa m) : mapa(m) {}

    // Copia del nivel con los enemigos en su posicion inicial
    Nivel cargar() const {
        Nivel copia = *this;
        for (int f = 0; f < 15; ++f)
            for (int c = 0; c < 15; ++c)
                if (copia.mapa[f][c] == 'Y') {
                    copia.enemigos.push_back(Enemigo({f, c}));
                    copia.mapa[f][c] = '.';
                }
        return copia;
    }
};

struct Candado {
    int llave;           // nivel donde esta la llave (0 = usa codigo)
    std::string codigo;
};

class Juego {
    std::map<int, Nivel> originales;
    // Tabla hash con las notas: numero de nivel -> texto de la pista
    std::unordered_map<int, std::string> notas;
    Nivel actual;
    Grafo grafo;
    Jugador jugador;
    std::set<int> desbloqueados{1};
    std::map<std::pair<int, int>, Candado> candados;
    int numNivel = 1;
    Pos inicio{1, 1};  // donde reapareces al reiniciar
    bool terminado = false;
    int pasos = 0;  // puntaje: entre menos, mejor

    // Casilla junto a la puerta que lleva a "origen"
    Pos junto(int origen) const {
        for (int f = 0; f < 15; ++f)
            for (int c = 0; c < 15; ++c)
                if (actual.mapa[f][c] == '0' + origen)
                    return {f, c == 0 ? 1 : 13};
        return {1, 1};
    }

    void entrar(int destino, int origen) {
        numNivel = destino;
        actual = originales.at(destino).cargar();
        inicio = origen ? junto(origen) : Pos{1, 1};
        jugador.pos = inicio;
        desbloqueados.insert(destino);
    }

    void reiniciar() {
        actual = originales.at(numNivel).cargar();
        jugador.pos = inicio;
    }

    void usarPuerta(int destino) {
        if (destino == numNivel) {  // lazo del grafo
            std::cout << "\n*** Portal trampa: vuelves al inicio ***\n";
            reiniciar();
            return;
        }
        if (destino != SALIDA && desbloqueados.count(destino)) {
            entrar(destino, numNivel);
            return;
        }
        if (destino < numNivel) {
            std::cout << "Aun no desbloqueas ese nivel.\n";
            return;
        }
        if (!grafo.conectados(numNivel, destino)) return;

        auto it = candados.find({numNivel, destino});
        if (it != candados.end()) {
            const Candado& k = it->second;
            if (k.llave && !jugador.llaves.count(k.llave)) {
                std::cout << "Cerrada. Necesitas la llave del nivel " << k.llave << ".\n";
                return;
            }
            if (!k.llave) {
                std::string intento;
                std::cout << "Codigo: ";
                std::cin >> intento;
                if (intento != k.codigo) {
                    std::cout << "Codigo incorrecto.\n";
                    return;
                }
            }
        }
        if (destino == SALIDA) {
            std::cout << "\nLOGRASTE ESCAPAR DE LA NAVE!\n";
            terminado = true;
        } else {
            entrar(destino, numNivel);
        }
    }

    bool atrapado() const {
        for (const Enemigo& e : actual.enemigos)
            if (e.getPos() == jugador.pos) return true;
        return false;
    }

    void mostrar() const {
        Mapa vista = actual.mapa;
        std::string puertas;
        for (int f = 0; f < 15; ++f)
            for (int c = 0; c < 15; ++c) {
                char& x = vista[f][c];
                if (x == '%') x = '#';
                else if (x == 'X' || (x >= '1' && x <= '9')) {
                    int d = x == 'X' ? SALIDA : x - '0';
                    x = d >= numNivel ? 'S' : 'E';
                    // La puerta secreta no se anuncia
                    if (!(numNivel == 1 && d == 8))
                        puertas += std::string(1, x) +
                            (d == SALIDA ? std::string(" (salida)") : std::to_string(d)) +
                            " en fila " + std::to_string(f) + "   ";
                }
            }
        for (const Enemigo& e : actual.enemigos) vista[e.getPos().f][e.getPos().c] = 'Y';
        vista[jugador.pos.f][jugador.pos.c] = 'P';

        std::cout << "\n=== NIVEL " << numNivel << " === Llaves: " << jugador.llaves.size() << '\n';
        for (const std::string& fila : vista) {
            for (char x : fila) std::cout << x << ' ';
            std::cout << '\n';
        }
        std::cout << puertas << '\n';
        std::cout << "Pasos: " << pasos << '\n';
    }

    void mover(char tecla) {
        Pos n = jugador.pos;
        if (tecla == 'w') --n.f;
        else if (tecla == 's') ++n.f;
        else if (tecla == 'a') --n.c;
        else if (tecla == 'd') ++n.c;
        else return;

        if (n.f < 0 || n.f >= 15 || n.c < 0 || n.c >= 15) return;
        char casilla = actual.mapa[n.f][n.c];
        if (casilla == '#') return;

        if (casilla == 'X' || (casilla >= '1' && casilla <= '9')) {
            int nivelAntes = numNivel;
            usarPuerta(casilla == 'X' ? SALIDA : casilla - '0');
            if (numNivel != nivelAntes || terminado) ++pasos;  // cruzar puerta cuenta
            return;  // si no se abre, no gastas turno
        }

        Pos antes = jugador.pos;
        jugador.pos = n;
        ++pasos;
        bool choque = atrapado();

        if (casilla == 'N') std::cout << "\nNOTA: " << notas[numNivel] << '\n';
        if (casilla == 'K') {
            jugador.llaves.insert(numNivel);
            originales[numNivel].mapa[n.f][n.c] = '.';  // no reaparece
            actual.mapa[n.f][n.c] = '.';
            std::cout << "\nRecogiste una llave.\n";
        }

        // Un paso del jugador = un paso de cada enemigo
        for (Enemigo& e : actual.enemigos) {
            Pos previa = e.getPos();
            e.patrullar(actual.mapa);
            // Tambien cuenta si se cruzan de frente
            if (e.getPos() == antes && previa == jugador.pos) choque = true;
        }
        if (choque || atrapado()) {
            std::cout << "\nTe atraparon! Se reinicia el nivel.\n";
            reiniciar();
        }
    }

    void crearNiveles();

public:
    Juego() {
        crearNiveles();
        entrar(1, 0);
    }

    int getPasos() const { return pasos; }

    // Regresa true si escapaste, false si saliste antes
    bool jugar() {
        std::cout << "Mueve con w/a/s/d + Enter. q para salir.\n";
        char tecla;
        while (!terminado) {
            mostrar();
            if (!(std::cin >> tecla) || tecla == 'q') break;
            mover(tecla);
        }
        return terminado;
    }
};

void Juego::crearNiveles() {
    const int aristas[][2] = {{1,2},{2,2},{2,3},{2,4},{1,8},{4,5},
                              {5,6},{6,7},{7,8},{8,9},{9,SALIDA}};
    for (auto& a : aristas) grafo.conectar(a[0], a[1]);

    candados[{2, 4}] = {3, ""};
    candados[{4, 5}] = {0, "314"};
    candados[{5, 6}] = {5, ""};
    candados[{7, 8}] = {0, "1308"};
    candados[{9, SALIDA}] = {9, ""};

    // Se llena la tabla hash de notas
    notas[1] = "No todas las paredes son reales... revisa lo mas profundo.";
    notas[3] = "Esta llave abre algo en la sala de los dos caminos.";
    notas[4] = "Los alienigenas adoran los primeros digitos de Pi (3 cifras).";
    notas[6] = "Mitad de un codigo: 13 _ _";
    notas[7] = "La otra mitad del codigo: _ _ 08";
    notas[8] = "La ultima puerta solo abre con la llave del nivel 9.";
    notas[9] = "Toma la llave y corre!";

    originales[1] = Nivel({
        "###############",
        "#.............#",
        "##.##########.#",
        "#.............#",
        "#######.#######",
        "#......N......#",
        "#.###########.#",
        "#.............#",
        "###.#######.###",
        "#.............2",
        "#######.#######",
        "#.............#",
        "##########%####",
        "#.............8",
        "###############"
    });

    originales[2] = Nivel({
        "###############",
        "1.............#",
        "##.##########.#",
        "#.............#",
        "#######.#######",
        "#.............3",
        "#.###########.#",
        "#......Y......#",
        "###.#######.###",
        "#.............2",
        "#######.#######",
        "#......Y......#",
        "##.##########.#",
        "#.............4",
        "###############"
    });

    originales[3] = Nivel({
        "###############",
        "2.............#",
        "##.##########.#",
        "#.............#",
        "#######.#######",
        "#......Y......#",
        "#.###########.#",
        "#......N......#",
        "###.#######.###",
        "#......Y......#",
        "#######.#######",
        "#.............#",
        "##.##########.#",
        "#............K#",
        "###############"
    });

    originales[4] = Nivel({
        "###############",
        "2.............#",
        "##.##########.#",
        "#.............#",
        "#######.#######",
        "#......N......#",
        "#.###########.#",
        "#......Y......#",
        "###.#######.###",
        "#.............#",
        "#######.#######",
        "#......Y......#",
        "##.##########.#",
        "#.............5",
        "###############"
    });

    originales[5] = Nivel({
        "###############",
        "4.............#",
        "##.##########.#",
        "#.............#",
        "#######.#######",
        "#......Y......#",
        "#.###########.#",
        "#............K#",
        "###.#######.###",
        "#......Y......#",
        "#######.#######",
        "#......Y......#",
        "##.##########.#",
        "#.............6",
        "###############"
    });

    originales[6] = Nivel({
        "###############",
        "5.............#",
        "##.##########.#",
        "#.............#",
        "#######.#######",
        "#.............#",
        "#.###########.#",
        "#......N......#",
        "###.#######.###",
        "#.............#",
        "#######.#######",
        "#.............#",
        "##.##########.#",
        "#.............7",
        "###############"
    });

    originales[7] = Nivel({
        "###############",
        "6.............#",
        "##.##########.#",
        "#......Y......#",
        "#######.#######",
        "#.............#",
        "#.###########.#",
        "#......N......#",
        "###.#######.###",
        "#......Y......#",
        "#######.#######",
        "#......Y......#",
        "##.##########.#",
        "#.............8",
        "###############"
    });

    originales[8] = Nivel({
        "###############",
        "1.............#",
        "##.##########.#",
        "#.............#",
        "#######.#######",
        "#......N......#",
        "#.###########.#",
        "7.............#",
        "###.#######.###",
        "#.............#",
        "#######.#######",
        "#.............#",
        "##.##########.#",
        "#.............9",
        "###############"
    });

    originales[9] = Nivel({
        "###############",
        "8.............#",
        "##.##########.#",
        "#......N......#",
        "#######.#######",
        "#......Y......#",
        "#.###########.#",
        "#............K#",
        "###.#######.###",
        "#......Y......#",
        "#######.#######",
        "#......Y......#",
        "##.##########.#",
        "#.............X",
        "###############"
    });
}

// Ranking de puntajes con un MONTICULO binario minimo
class Ranking {
    using Puntaje = std::pair<int, std::string>;  // {pasos, nombre}
    // std::greater deja en la cima al de menos pasos
    std::priority_queue<Puntaje, std::vector<Puntaje>,
                        std::greater<Puntaje>> monticulo;
public:
    void agregar(const std::string& nombre, int pasos) {
        monticulo.push({pasos, nombre});
    }

    void mostrar() const {
        auto copia = monticulo;  // copia para no vaciar el original
        std::cout << "\n=== RANKING (menos pasos es mejor) ===\n";
        for (int lugar = 1; !copia.empty(); ++lugar) {
            std::cout << lugar << ". " << copia.top().second
                      << " - " << copia.top().first << " pasos\n";
            copia.pop();
        }
    }
};

int main() {
    Ranking ranking;
    char otra = 's';

    while (otra == 's') {
        Juego juego;  // cada partida empieza desde cero
        if (juego.jugar()) {
            std::string nombre;
            std::cout << "Tu nombre (sin espacios): ";
            std::cin >> nombre;
            ranking.agregar(nombre, juego.getPasos());
        }
        ranking.mostrar();
        std::cout << "Jugar otra vez? (s/n): ";
        if (!(std::cin >> otra)) break;
    }
}