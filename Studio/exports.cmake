# cmake -DIN=<all symbols> -DOUT=<file> -P exports.cmake: keeps the functions of the engine, for the scripts in GameScripts.dll.
file(STRINGS "${IN}" lines REGEX "^[ \t]*[?][?]?[0-9A-Za-z_]+(@[A-Za-z_][0-9A-Za-z_]*)*@engine@@")
list(JOIN lines "\n" text)
file(WRITE "${OUT}" "EXPORTS\n${text}\n")
