# Baucontainer fuer BlueWhaleSlicer. Enthaelt nur Systempakete; Quellcode, Abhaengigkeiten,
# Zwischenstaende und ccache liegen ausserhalb (siehe bws.sh) und bleiben zwischen den Laeufen erhalten.
FROM ubuntu:24.04
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends sudo ca-certificates curl tar git \
    ccache mold lld clang-18 ninja-build gdb python3-numpy python3-scipy \
    xvfb openbox xdotool scrot imagemagick xauth locales fonts-dejavu-core libgl1-mesa-dri
COPY build_linux.sh /tmp/o/build_linux.sh
COPY scripts/linux.d /tmp/o/scripts/linux.d
RUN cd /tmp/o && chmod +x build_linux.sh && ./build_linux.sh -ur && rm -rf /var/lib/apt/lists/* /tmp/o
RUN locale-gen en_US.UTF-8 de_DE.UTF-8
ENV LC_ALL=en_US.UTF-8
