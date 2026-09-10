#!/bin/zsh
cd "${0:A:h}"
if [[ ! -d node_modules/vgpu ]]; then
  npm install --no-audit --no-fund || exit 1
fi
if curl -fsS 'http://127.0.0.1:5187' >/dev/null 2>&1; then
  open 'http://127.0.0.1:5187'
  exit 0
fi
npm run dev &
planet_server_pid=$!
trap 'kill "$planet_server_pid" 2>/dev/null' EXIT INT TERM
for attempt in {1..60}; do
  if curl -fsS 'http://127.0.0.1:5187' >/dev/null 2>&1; then
    open 'http://127.0.0.1:5187'
    break
  fi
  sleep 0.25
done
wait "$planet_server_pid"
