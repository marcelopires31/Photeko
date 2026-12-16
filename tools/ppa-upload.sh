#!/bin/bash
# Envia o Photeko para um PPA do Launchpad (um pacote-fonte por versão do Ubuntu).
#
# Uso (dentro da pasta do código, ou seja, do clone do GitHub):
#   bash tools/ppa-upload.sh SEU_USUARIO_LAUNCHPAD/NOME_DO_PPA [séries...]
#   ex.: bash tools/ppa-upload.sh marcelopires31/photeko noble resolute
#
# Antes (uma vez só):
#   sudo apt install devscripts debhelper dput gnupg
#   - chave GPG criada e registrada no Launchpad (veja o guia)
#   - variáveis DEBFULLNAME e DEBEMAIL iguais ao nome/e-mail da chave GPG
#
# Para mandar uma correção da mesma versão, use REV=2 (gera ~noble2 etc.).
set -e

PPA="$1"; shift || true
[ -n "$PPA" ] || { sed -n 2,14p "$0"; exit 1; }
SERIES="${*:-noble resolute}"
REV="${REV:-1}"
: "${DEBFULLNAME:?defina DEBFULLNAME, ex.: export DEBFULLNAME=\"Marcelo Pires\"}"
: "${DEBEMAIL:?defina DEBEMAIL com o e-mail da sua chave GPG}"
for t in dpkg-buildpackage dput gpg dh; do
	command -v $t >/dev/null || { echo "Falta $t: sudo apt install devscripts debhelper dput gnupg"; exit 1; }
done
gpg --list-secret-keys "$DEBEMAIL" >/dev/null 2>&1 || { echo "Nenhuma chave GPG para $DEBEMAIL"; exit 1; }

SRC="$(cd "$(dirname "$0")/.." && pwd)"
VER="$(sed -n '1s/^photeko (\([^~)]*\).*/\1/p' "$SRC/debian/changelog")"
OUT="$(mktemp -d /tmp/photeko-ppa.XXXXXX)"
echo "Versão $VER, séries: $SERIES  (arquivos em $OUT)"

for S in $SERIES; do
	D="$OUT/$S/photeko"
	mkdir -p "$D"
	( cd "$SRC" && git ls-files -z | xargs -0 cp --parents -t "$D" )
	cat > "$D/debian/changelog" <<CH
photeko ($VER~$S$REV) $S; urgency=medium

  * Photeko $VER for Ubuntu $S.

 -- $DEBFULLNAME <$DEBEMAIL>  $(LC_ALL=C date -R)
CH
	sed -i "s/^Maintainer: .*/Maintainer: $DEBFULLNAME <$DEBEMAIL>/" "$D/debian/control"
	( cd "$D" && dpkg-buildpackage -S -d -k"$DEBEMAIL" )
	dput "ppa:$PPA" "$OUT/$S/photeko_${VER}~${S}${REV}_source.changes"
done
echo
echo "Enviado! Acompanhe a compilação em https://launchpad.net/~${PPA%%/*}/+archive/ubuntu/${PPA#*/}/+packages"
