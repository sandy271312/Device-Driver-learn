savedcmd_/home/sandeep/ldd/mychardev.mod := printf '%s\n'   mychardev.o | awk '!x[$$0]++ { print("/home/sandeep/ldd/"$$0) }' > /home/sandeep/ldd/mychardev.mod
