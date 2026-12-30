#!/data/data/com.termux/files/usr/bin/bash
set -e

REPO="agustsirk/eat-the-earth-r36"
ZIP_URL="https://raw.githubusercontent.com/${REPO}/main/eattheearth-r36ultra-portmaster.zip"

# Auto-detect phone Wi-Fi subnet and target .61 (or override with first arg, e.g. ./install_r36_termux.sh 192.168.1.61)
if [ -n "$1" ]; then
  TARGET_IP="$1"
else
  SUBNET=$(ip -4 route get 1.1.1.1 2>/dev/null | awk '{for(i=1;i<=NF;i++) if($i=="src") print $(i+1)}' | cut -d. -f1-3)
  [ -z "$SUBNET" ] && SUBNET="192.168.1"
  TARGET_IP="${SUBNET}.61"
fi

echo "==> Preparando Termux (curl, unzip, openssh)..."
pkg install -y curl unzip openssh >/dev/null 2>&1 || true

TMPDIR="$HOME/.cache/eattheearth_install"
rm -rf "$TMPDIR" && mkdir -p "$TMPDIR"
echo "==> Descargando Eat the Earth (R36 Ultra ARM64) desde GitHub..."
curl -fL "$ZIP_URL" -o "$TMPDIR/eattheearth.zip"

# Detect SSH user on R36 Ultra (ArkOS: ark/ark, EmuELEC/ROCKNIX/AmberELEC/Batocera: root/emuelec|rocknix|linux)
SSH_USER="${2:-}"
if [ -z "$SSH_USER" ]; then
  echo "==> Conectando a la R36 Ultra en ${TARGET_IP}..."
  echo "    (ArkOS usa usuario 'ark' / clave 'ark'; EmuELEC/ROCKNIX/Batocera usan 'root')"
  read -r -p "Usuario SSH en ${TARGET_IP} [root/ark, Enter=ark]: " SSH_USER
  [ -z "$SSH_USER" ] && SSH_USER="ark"
fi

echo "==> Subiendo e instalando en ${SSH_USER}@${TARGET_IP}..."
scp -o StrictHostKeyChecking=no "$TMPDIR/eattheearth.zip" "${SSH_USER}@${TARGET_IP}:/tmp/eattheearth.zip"

ssh -o StrictHostKeyChecking=no "${SSH_USER}@${TARGET_IP}" 'bash -s' <<'EOF'
set -e
for d in /roms2/ports /roms/ports /storage/roms/ports /userdata/roms/ports; do
  if [ -d "$d" ]; then
    PORTS_DIR="$d"
    break
  fi
done
if [ -z "$PORTS_DIR" ]; then
  PORTS_DIR="/roms/ports"
  mkdir -p "$PORTS_DIR"
fi
echo "==> Instalando en $PORTS_DIR ..."
unzip -o /tmp/eattheearth.zip -d "$PORTS_DIR"
chmod +x "$PORTS_DIR/Eat the Earth.sh" "$PORTS_DIR/eattheearth/eattheearth.aarch64"
rm -f /tmp/eattheearth.zip
echo "==> LISTO! Reinicia EmulationStation o refresca Ports y abre: Eat the Earth"
EOF

rm -rf "$TMPDIR"
echo "==> Instalacion terminada en ${TARGET_IP}!"
