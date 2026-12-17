# TNN.Home

## Prerequisites

### Development 
- Docker

### Release
TBA

## Development

### MQTT Brokers
Setup broker containers once
```bash
docker run -d -t --name tnn-mosquitto -p 1883:1883 docker.io/library/eclipse-mosquitto:2.1.2-alpine
docker cp brokers/mosquitto.conf tnn-mosquitto:/mosquitto/config/mosquitto.conf
docker restart tnn-mosquitto
docker run -d -t --name tnn-nanomq -p 1884:1883 docker.io/emqx/nanomq:0.25.6-slim
```
It it exists you can start it again with
```bash
docker start tnn-nanomq
docker start tnn-mosquitto
```

### ESP IDF

#### Ubuntu
```bash
echo "deb [trusted=yes] https://dl.espressif.com/dl/eim/apt/ stable main" | sudo tee /etc/apt/sources.list.d/espressif.list
sudo apt update
sudo apt install eim-cli
eim install -i v6.1
```

#### Arch
```bash
sudo pacman -S eim-cli
sudo pacman -S --needed libgcrypt glib2 pixman sdl2 libslirp
eim install -i v6.1
```

Open idf venv with:
```bash
source ~/.espressif/tools/activate_idf_v6.1.sh
export PATH="$IDF_TOOLS_PATH/tools/qemu-xtensa/esp_develop_9.2.2_20260417/qemu/bin:$PATH"
```

### Building
GCC
```bash
cmake --preset debug && cmake --build --preset debug
```

Clang
```bash
cmake --preset debug-clang && cmake --build --preset debug-clang
```

Release unity
```bash
cmake --preset release-unity && cmake --build --preset release-unity
```