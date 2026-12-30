# guyghtOS in a container, for a computer that has Docker and no Linux desktop (a Mac, Windows), or to try it without
# installing anything. It is built from GitHub with the same steps as docs/try-it.md, runs as tablet.sh runs it on a
# PC, and a browser shows its two windows (noVNC).
#
#   docker build -t guyghtos - < Dockerfile                  (no other file is needed: it downloads the two repos itself)
#   docker run --rm -p 127.0.0.1:6080:6080 guyghtos          then open http://localhost:6080
#
# The mouse in the browser is the wand: moved, it is held over the glass; its button is the wand on the glass.
# 127.0.0.1: the port is open to this computer only. The picture in the browser has no password.
#
# THE READY-BUILT DOWNLOAD comes out of the first stage, the built tree for a Linux PC that has no compiler:
#   docker build --target build -t guyghtos-build - < Dockerfile
#   docker run --rm guyghtos-build sh -c 'cat /guyght/guyghtos-linux-*.tar.gz' > guyghtos-linux-$(docker run --rm guyghtos-build uname -m).tar.gz
# Debian 12 on purpose: the oldest system whose python3 is the 3.11 the Tools app wants, so what is built here runs on
# anything newer (Ubuntu 24.04, Mint 22, Fedora) and not on anything older, whose C library is older than this one's.
FROM debian:12 AS build
# (their names are not GUYGHT and TESTOLOMEW: an ARG is in the environment of every RUN, and the Makefile's own
# TESTOLOMEW is the folder Testolomew is in)
ARG GUYGHT_BRANCH=main
ARG TESTOLOMEW_BRANCH=v6-body
RUN apt-get update && apt-get install -y --no-install-recommends ca-certificates git g++ make libx11-dev libxext-dev libxpm-dev && rm -rf /var/lib/apt/lists/*
WORKDIR /guyght
RUN git clone --depth 1 --filter=blob:none --sparse -b $GUYGHT_BRANCH https://github.com/Architeuthis-Flux/GuyghtPhone \
 && git -C GuyghtPhone sparse-checkout set Beagle src tools \
 && git clone --depth 1 --filter=blob:none --sparse -b $TESTOLOMEW_BRANCH https://github.com/Architeuthis-Flux/Testolomew \
 && git -C Testolomew sparse-checkout set src
RUN cd GuyghtPhone/Beagle && make hubba desk && make -C sand && make -C circuit && make -C semi semi
# The tree as it runs: the programs just built and everything they read, with the source they were built from (Circuit
# and Semi are GPL, and the window manager's terms ask that its notices go with it: desk/mlvwm-src). Not the compiler's
# leftovers, and not the copy of Testolomew's files the build made beside them.
RUN mkdir guyghtos && cp -a GuyghtPhone/Beagle GuyghtPhone/tools GuyghtPhone/LICENSE GuyghtPhone/README.md guyghtos/ \
 && find guyghtos -name '*.o' -delete && rm -rf guyghtos/Beagle/probeled guyghtos/Beagle/magarray \
 && git -C GuyghtPhone rev-parse HEAD > guyghtos/BUILT-FROM.txt && git -C Testolomew rev-parse HEAD >> guyghtos/BUILT-FROM.txt \
 && tar czf guyghtos-linux-$(uname -m).tar.gz guyghtos

FROM debian:12-slim
RUN apt-get update && apt-get install -y --no-install-recommends xvfb xfonts-base xfonts-75dpi xfonts-100dpi x11-utils x11-apps xterm xdotool \
      python3 python3-xlib python3-pil libx11-6 libxext6 libxpm4 procps x11vnc novnc websockify \
 && rm -rf /var/lib/apt/lists/* \
 && printf '<!doctype html><meta http-equiv="refresh" content="0; url=vnc.html?autoconnect=1&resize=scale"><title>guyghtOS</title>\n' > /usr/share/novnc/index.html \
 && useradd -m guyght
COPY --from=build --chown=guyght /guyght/guyghtos /home/guyght/guyghtos
USER guyght
WORKDIR /home/guyght
EXPOSE 6080
CMD ["sh", "guyghtos/Beagle/docker-start.sh"]
