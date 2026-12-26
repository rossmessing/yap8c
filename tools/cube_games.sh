#!/bin/bash
# cube_games.sh LIST OUT: on the Cube, plays the games in /tmp/watch/c/LIST in PICO-8 and the new yap8c; results go to OUT
ssh -S "$(dirname "$0")/../build/cube/ssh.sock" -o BatchMode=yes root@muos.local "cd /tmp/watch/c; mkdir -p $2; sed 's/out2/$2/g' two.sh > $2.sh; chmod +x $2.sh; rm -f done_$2
nohup sh -c '. ./env.sh; nice xargs -P 4 -n 1 ./$2.sh < $1 > run_$2.log 2>&1; touch done_$2' > /dev/null 2>&1 < /dev/null &"
