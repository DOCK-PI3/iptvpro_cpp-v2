#!/bin/bash

# --- CONFIGURACIÓN ---
APP_DIR="$HOME/Desktop/iptvpro_cpp"
BUILD_DIR="$APP_DIR/build"
ICON_PATH="/home/mabe/Desktop/iptvpro_cpp/iptv-icon.png"
DESKTOP_FILE="$HOME/.local/share/applications/iptv_pro.desktop"

echo "🚀 Iniciando Instalador Pro (x86_64 / RPi5) 🚀"
ARCH=$(uname -m)

# 1. Dependencias según Arquitectura
sudo apt update
sudo apt install -y build-essential cmake pkg-config qt6-base-dev libmpv-dev libsqlite3-dev qt6-network-dev wget

if [ "$ARCH" == "x86_64" ]; then
    echo "💻 Configurando PC (x86_64)..."
    sudo apt install -y ffmpeg libavcodec-extra qt6-base-* ubuntu-restricted-extras mpv
else
    echo "🍓 Configurando RPi5 (aarch64)..."
    sudo apt install -y ffmpeg mesa-vdpau-drivers alsa pulseaudio libv4l-dev mpv cmake make clang-21 ubuntu-restricted-extras qt6-base-* mpv libmpv-dev build-essential
fi

# 2. Compilación Nativa
mkdir -p "$BUILD_DIR"
cd "$BUILD_DIR"
echo "🛠️ Compilando código fuente..."
cmake ..
make -j$(nproc)
strip iptv_pro  # Optimizar tamaño del binario

# 3. Configuración MPV (Sin CUDA y con Buffer)
if [ ! -f "mpv.conf" ]; then
    echo "⚙️ Generando mpv.conf optimizado..."
    echo -e "vo=gpu\ngpu-api=opengl\nhwdec=auto-safe\ncache=yes\ndemuxer-max-bytes=150M\nmsg-level=all=warn" > mpv.conf
fi

# 4. Icono y Acceso Directo
echo "🖼️ Configurando acceso directo e icono..."
if [ ! -f "$ICON_PATH" ]; then
    # Descargamos un icono de TV gratuito (o usa el tuyo si ya existe)
    wget -O "$ICON_PATH" "https://flaticon.com" || touch "$ICON_PATH"
fi

# Crear el archivo .desktop para el menú
cat <<EOF > "$DESKTOP_FILE"
[Desktop Entry]
Type=Application
Name=IPTV Pro Nativo
Comment=Reproductor IPTV Potente C++
Exec=$BUILD_DIR/iptv_pro
Icon=$ICON_PATH
Terminal=false
Categories=Video;AudioVideo;Player;
EOF

chmod +x "$DESKTOP_FILE"

echo "------------------------------------------------"
echo "✅ ¡TODO LISTO!"
echo "1. El programa está en: $BUILD_DIR/iptv_pro"
echo "2. Ya aparece en tu MENÚ DE APLICACIONES (Sonido y Vídeo)"
echo "3. Usa la tecla 'F' para Modo Cine , 'R' para Grabar y 'ESC' para salir"
echo "------------------------------------------------"
