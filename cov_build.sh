##########################################################################
# If not stated otherwise in this file or this component's LICENSE
# file the following copyright and licenses apply:
#
# Copyright 2024 RDK Management
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
# http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
##########################################################################


WORKDIR=`pwd`

## Build and install critical dependency
export ROOT=/usr
export INSTALL_DIR=${ROOT}/local
mkdir -p $INSTALL_DIR

cd $ROOT
#Build rbus

cd $WORKDIR

export INSTALL_DIR='/usr/local'
export top_srcdir=`pwd`
export top_builddir=`pwd`

autoreconf --install

cd ${ROOT}
rm -rf iarmmgrs
git clone https://github.com/rdkcentral/iarmmgrs.git
cp iarmmgrs/sysmgr/include/sysMgr.h /usr/local/include
cp iarmmgrs/maintenance/include/maintenanceMGR.h /usr/local/include

cd ${ROOT}
rm -rf rdk_logger
git clone https://github.com/rdkcentral/rdk_logger.git
cp rdk_logger/include/* /usr/local/include

cd ${ROOT}
rm -rf telemetry
git clone https://github.com/rdkcentral/telemetry.git
cd telemetry
cp include/*.h /usr/local/include
sh  build_inside_container.sh

cd ${ROOT}
git clone https://github.com/rdkcentral/common_utilities.git -b feature/upload_L2
cd common_utilities
autoreconf -i
./configure --enable-rdkcertselector --prefix=${INSTALL_DIR} CFLAGS="-Wno-stringop-truncation -DL2_TEST_ENABLED -DRDK_LOGGER"
cp uploadutils/*.h /usr/local/include
make
make install

cd $WORKDIR
# --coverage / -DUSECOV instrument dcm-agent, uploadstblogs, usbLogUpload and backup_logs for L2 lcov reports (see test/l2_coverage.sh)
./configure --prefix=${INSTALL_DIR} CFLAGS="-DRDK_LOGGER -DHAS_MAINTENANCE_MANAGER -DL2_TEST_ENABLED -DUSECOV -I$ROOT/iarmmgrs/maintenance/include -g -O0 --coverage" LDFLAGS="--coverage"
make && make install

# Build the direct-call uploadSTBLogs tests used by run_uploadstblogs_l2.sh.
# Process-level L2 tests cannot cover most internal error and boundary branches.
cd "$WORKDIR/uploadstblogs/unittest"
automake --add-missing
autoreconf --install
./configure --enable-coverage
make
cd "$WORKDIR"
