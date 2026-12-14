#include <fstream>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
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
// # pared   . paso   % pared falsa   N nota   K llave
// Y enemigo horizontal   V enemigo vertical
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

// Clase base de los enemigos
class Enemigo {
protected:
    Pos pos;
    int dir = 1;
public:
    Enemigo(Pos p) : pos(p) {}
    virtual ~Enemigo() = default;  // destructor virtual
    Pos getPos() const { return pos; }
    virtual void patrullar(const Mapa& m) = 0;  // cada hijo la redefine
    virtual char simbolo() const = 0;
};

// Herencia: patrulla de izquierda a derecha
class EnemigoHorizontal : public Enemigo {
public:
    EnemigoHorizontal(Pos p) : Enemigo(p) {}
    void patrullar(const Mapa& m) override {
        if (m[pos.f][pos.c + dir] != '.') dir = -dir;
        if (m[pos.f][pos.c + dir] == '.') pos.c += dir;
    }
    char simbolo() const override { return 'Y'; }
};

// Herencia: patrulla de arriba a abajo
class EnemigoVertical : public Enemigo {
public:
    EnemigoVertical(Pos p) : Enemigo(p) {}
    void patrullar(const Mapa& m) override {
        if (m[pos.f + dir][pos.c] != '.') dir = -dir;
        if (m[pos.f + dir][pos.c] == '.') pos.f += dir;
    }
    char simbolo() const override { return 'V'; }
};

class Jugador {
private:
    Pos pos{1, 1};
    // Tabla hash con las llaves recogidas (se guarda el numero del nivel)
    std::unordered_set<int> llaves;
public:
    Jugador() = default;
    Pos getPos() const { return pos; }
    void setPos(Pos p) { pos = p; }
    void agregarLlave(int nivel) { llaves.insert(nivel); }
    bool tieneLlave(int nivel) const { return llaves.count(nivel) > 0; }
    std::size_t numLlaves() const { return llaves.size(); }
};

class Nivel {
private:
    Mapa mapa;
    // Punteros de la clase base (polimorfismo)
    std::vector<std::shared_ptr<Enemigo>> enemigos;
public:
    Nivel() = default;
    Nivel(Mapa m) : mapa(m) {}

    const Mapa& getMapa() const { return mapa; }
    char celda(Pos p) const { return mapa[p.f][p.c]; }
    void vaciar(Pos p) { mapa[p.f][p.c] = '.'; }

    // Copia del nivel con los enemigos en su posicion inicial
    Nivel cargar() const {
        Nivel copia(mapa);
        for (int f = 0; f < 15; ++f)
            for (int c = 0; c < 15; ++c) {
                char x = mapa[f][c];
                if (x == 'Y')
                    copia.enemigos.push_back(std::make_shared<EnemigoHorizontal>(Pos{f, c}));
                else if (x == 'V')
                    copia.enemigos.push_back(std::make_shared<EnemigoVertical>(Pos{f, c}));
                else
                    continue;
                copia.mapa[f][c] = '.';
            }
        return copia;
    }

    bool hayEnemigoEn(Pos p) const {
        for (const auto& e : enemigos)
            if (e->getPos() == p) return true;
        return false;
    }

    // Mueve a los enemigos; regresa true si alguno se cruza con el jugador
    bool moverEnemigos(Pos antes, Pos ahora) {
        bool cruce = false;
        for (auto& e : enemigos) {
            Pos previa = e->getPos();
            e->patrullar(mapa);  // se ejecuta la version de cada hijo
            if (e->getPos() == antes && previa == ahora) cruce = true;
        }
        return cruce;
    }

    void dibujarEnemigos(Mapa& vista) const {
        for (const auto& e : enemigos)
            vista[e->getPos().f][e->getPos().c] = e->simbolo();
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
                if (actual.getMapa()[f][c] == '0' + origen)
                    return {f, c == 0 ? 1 : 13};
        return {1, 1};
    }

    void entrar(int destino, int origen) {
        numNivel = destino;
        actual = originales.at(destino).cargar();
        inicio = origen ? junto(origen) : Pos{1, 1};
        jugador.setPos(inicio);
        desbloqueados.insert(destino);
    }

    void reiniciar() {
        actual = originales.at(numNivel).cargar();
        jugador.setPos(inicio);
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
            if (k.llave && !jugador.tieneLlave(k.llave)) {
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

    void mostrar() const {
        Mapa vista = actual.getMapa();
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
        actual.dibujarEnemigos(vista);
        vista[jugador.getPos().f][jugador.getPos().c] = 'P';

        std::cout << "\n=== NIVEL " << numNivel << " === Llaves: " << jugador.numLlaves() << '\n';
        for (const std::string& fila : vista) {
            for (char x : fila) std::cout << x << ' ';
            std::cout << '\n';
        }
        std::cout << puertas << '\n';
        std::cout << "Pasos: " << pasos << '\n';
    }

    void mover(char tecla) {
        Pos n = jugador.getPos();
        if (tecla == 'w') --n.f;
        else if (tecla == 's') ++n.f;
        else if (tecla == 'a') --n.c;
        else if (tecla == 'd') ++n.c;
        else return;

        if (n.f < 0 || n.f >= 15 || n.c < 0 || n.c >= 15) return;
        char casilla = actual.celda(n);
        if (casilla == '#') return;

        if (casilla == 'X' || (casilla >= '1' && casilla <= '9')) {
            int nivelAntes = numNivel;
            usarPuerta(casilla == 'X' ? SALIDA : casilla - '0');
            if (numNivel != nivelAntes || terminado) ++pasos;  // cruzar puerta cuenta
            return;  // si no se abre, no gastas turno
        }

        Pos antes = jugador.getPos();
        jugador.setPos(n);
        ++pasos;
        bool choque = actual.hayEnemigoEn(n);

        if (casilla == 'N') std::cout << "\nNOTA: " << notas[numNivel] << '\n';
        if (casilla == 'K') {
            jugador.agregarLlave(numNivel);
            originales[numNivel].vaciar(n);  // no reaparece
            actual.vaciar(n);
            std::cout << "\nRecogiste una llave.\n";
        }

        // Un paso del jugador = un paso de cada enemigo
        if (actual.moverEnemigos(antes, n)) choque = true;
        if (choque || actual.hayEnemigoEn(n)) {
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
        "###.#######V###",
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
        "###V#######.###",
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
        "###.#######V###",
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

// Ranking de puntajes con un MONTICULO binario minimo,
// guardado en un archivo binario (.dat)
class Ranking {
private:
    // Registro de tamano fijo, sin punteros
    struct Registro {
        char nombre[20];
        int pasos;
    };
    using Puntaje = std::pair<int, std::string>;  // {pasos, nombre}
    // std::greater deja en la cima al de menos pasos
    std::priority_queue<Puntaje, std::vector<Puntaje>,
                        std::greater<Puntaje>> monticulo;
    const std::string archivo = "ranking.dat";

    void cargar() {
        std::ifstream in(archivo, std::ios::binary);
        if (!in.is_open()) return;  // primera vez: aun no existe
        Registro r;
        while (in.read(reinterpret_cast<char*>(&r), sizeof(r))) {
            r.nombre[19] = '\0';
            monticulo.push({r.pasos, r.nombre});
        }
        in.close();
    }

    void guardar(const Registro& r) const {
        std::ofstream out(archivo, std::ios::binary | std::ios::app);
        if (!out.is_open()) {
            std::cout << "No se pudo abrir " << archivo << '\n';
            return;
        }
        out.write(reinterpret_cast<const char*>(&r), sizeof(r));
        out.close();
        if (out.fail()) std::cout << "Error al guardar " << archivo << '\n';
    }

public:
    Ranking() { cargar(); }

    void agregar(const std::string& nombre, int pasos) {
        Registro r{};  // todo en ceros
        nombre.copy(r.nombre, sizeof(r.nombre) - 1);
        r.pasos = pasos;
        monticulo.push({pasos, r.nombre});
        guardar(r);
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