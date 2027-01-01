#!/bin/bash

# Copy docs if destination is empty
if [ ! -d "/app/game/docs" ] || [ -z "$(ls -A /app/game/docs)" ]; then
    echo "Copying docs-original to docs..."
    cp -r /app/game/docs-original/* /app/game/docs/
fi

# Copy configs if destination is empty
if [ ! -d "/app/game/configs" ] || [ -z "$(ls -A /app/game/configs)" ]; then
    echo "Copying configs-original to configs..."
    cp -r /app/game/configs-original/* /app/game/configs/
fi

# Run the game. This script stays its parent: if the game were the process 1, @restart would end the container.
/app/game/netmush --debug &
game=$!

# "docker stop" sends its signal to this script only: the game must get it, to save its database
trap 'kill -TERM "$game"' TERM INT

# The signal also ends wait: wait again until the game has stopped
wait "$game"
status=$?

while kill -0 "$game" 2>/dev/null; do
    wait "$game"
    status=$?
done

exit "$status"
