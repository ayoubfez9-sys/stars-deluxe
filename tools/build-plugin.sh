#!/bin/sh
# Build plugin/usum-onescreen.3gx on the Mac, inside the devkitARM container in a Lima VM.
# One-time setup is in docs/PROTOTYPE.md ("Plugin toolchain"). Output: plugin/usum-onescreen.3gx
R="$(cd "$(dirname "$0")/.." && pwd)"
export PATH="$R/.local/lima/bin:$PATH" LIMA_HOME="$R/.local/lima/home"
limactl list -q 2>/dev/null | grep -qx dkp || { echo "no Lima VM named dkp"; exit 1; }
# `limactl start` sometimes never returns (21 Dec, four times): give it 100 s.
start_vm() {
  limactl start dkp --tty=false >/dev/null 2>&1 & p=$!
  n=0; while kill -0 $p 2>/dev/null && [ $n -lt 100 ]; do sleep 1; n=$((n+1)); done
  kill $p 2>/dev/null && { echo "the VM hung at start"; limactl stop -f dkp >/dev/null 2>&1; }
  return 0
}
[ "$(limactl list dkp --format '{{.Status}}')" = Running ] || start_vm
# A fresh start sometimes comes up without ssh (13 Dec, twice): stop it hard and start again.
for try in 1 2 3; do
  limactl shell dkp true >/dev/null 2>&1 && break
  limactl stop -f dkp >/dev/null 2>&1; sleep 2; start_vm
done
exec limactl shell dkp nerdctl run --rm --platform linux/amd64 -v "$R/plugin:/src" -w /src devkitpro/devkitarm:latest \
  sh -c 'sh tools/ci/install-deps.sh .ci-pkgs >/tmp/deps.log 2>&1 || { tail -20 /tmp/deps.log; exit 1; }; make "$@"' sh "$@"
