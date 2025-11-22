#!/bin/bash
if [ -f bot.pid ]; then
  PID=$(cat bot.pid)
  if ps -p $PID > /dev/null; then
    kill $PID
    echo "Bot zatrzymany (PID: $PID)"
    rm bot.pid
  else
    echo "Bot już nie działa."
    rm bot.pid
  fi
else
  echo "Bot nie jest uruchomiony (brak pliku bot.pid)"
fi
