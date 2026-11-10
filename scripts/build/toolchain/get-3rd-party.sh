#!/bin/bash
# Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
# SPDX-License-Identifier: BSD-3-Clause-Clear

if [ ! -d $THIRD_PARTY_DIR ]; then
  mkdir -p $THIRD_PARTY_DIR
fi
cd $THIRD_PARTY_DIR

qcdownload() {
  url=$1
  file=$2
  md5=$3
  if [ ! -f $file ]; then
    counter=1
    while [ $counter -le 10 ]; do
      if [ ! -z $THIRD_PARTY_CACHE ] && [ -f $THIRD_PARTY_CACHE/$file ]; then
        cp $THIRD_PARTY_CACHE/$file .
      else
        wget $url -O $file --no-check-certificate
      fi
      md5_=($(md5sum $file))
      if [ "$md5_" = "$md5" ]; then
        echo "Package $file downloaded"
        break
      fi
      rm -f $file
      if [ $counter -eq 10 ]; then
        echo "Failed to download $file"
        exit -1
      fi
      echo "Retry $counter/10 for $file failed, waiting ${RETRY_WAIT_SECONDS:-10}s before next attempt..."
      sleep "${RETRY_WAIT_SECONDS:-10}"
      ((counter++))
    done
  else
    echo "Found $file"
  fi
}

if [ "$ENABLE_TINYVIZ" == "ON" ] ; then
  qcdownload https://www.libsdl.org/release/SDL2-2.0.14.tar.gz SDL2-2.0.14.tar.gz 76ed4e6da9c07bd168b2acd9bfefab1b
  qcdownload https://sourceforge.net/projects/sdl2gfx/files/SDL2_gfx-1.0.4.tar.gz SDL2_gfx-1.0.4.tar.gz 15f9866c6464ca298f28f62fe5b36d9f
  qcdownload https://www.libsdl.org/projects/SDL_ttf/release/SDL2_ttf-2.0.15.tar.gz SDL2_ttf-2.0.15.tar.gz 04fe06ff7623d7bdcb704e82f5f88391
  qcdownload https://dl.dafont.com/dl/?f=liberation_sans liberation_sans.zip c553a360214638956a561ce5538e49cc
fi # ENABLE_TINYVIZ

JSON_VERSION=3.11.3
qcdownload https://git.codelinaro.org/clo/yocto-mirrors/github/nlohmann/json/-/archive/v${JSON_VERSION}/json-v${JSON_VERSION}.tar.gz json-${JSON_VERSION}.tar.gz ccf92ffbb235caed3c5ab3f35ecf4405
ln -fs json-${JSON_VERSION}.tar.gz json.tar.gz
qcdownload https://git.codelinaro.org/clo/yocto-mirrors/github/google/googletest/-/archive/release-1.10.0/googletest-release-1.10.0.tar.gz googletest-1.10.0.tar.gz ecd1fa65e7de707cd5c00bdac56022cd
