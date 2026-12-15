# Fighterjet.cpp
#id:231-115-323

A C++ / FreeGLUT fighter jet arcade game.

## Build

```bash
sudo apt-get install -y freeglut3-dev
g++ -std=c++17 fighterjet.cpp -o fighterjet -lglut -lGL -lGLU
```

## Run

```bash
./fighterjet
```

### Controls

- `A/D` or `Left/Right`: turn
- `W/S` or `Up/Down`: speed
- `Space`: fire missiles
- `P`: pause
- `R`: restart
- `Esc`: exit
