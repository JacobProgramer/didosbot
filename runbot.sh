#!/bin/bash
nohup python3 bot.py > bot.log 2>&1 &
echo $! > bot.pid
echo "Bot uruchomiony (PID: $(cat bot.pid))"
