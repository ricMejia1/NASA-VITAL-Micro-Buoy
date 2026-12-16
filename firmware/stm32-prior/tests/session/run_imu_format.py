from pathlib import Path
import subprocess
root=Path(__file__).resolve().parents[2]
s=(root/'Core/Src/main.c').read_text();a=s.index('static void formatImu(');b=s.index('// PB7 is configured here',a)
pre='''#include <stdint.h>\n#include <stdio.h>\n#include <math.h>\n#include <string.h>\n#include <assert.h>\ntypedef struct {float x,y,z;} V; typedef struct {float roll,pitch,heading;V accel,gyro;uint8_t tiltValid,headingValid,accelValid,gyroValid;} IMU_Data;\n'''
post='''\nint main(void){char o[9][10];IMU_Data x={0};x.tiltValid=x.headingValid=x.accelValid=x.gyroValid=1;x.roll=181;x.pitch=NAN;x.heading=-1;x.accel.x=10001;x.accel.y=-10000;x.accel.z=1;x.gyro.x=INFINITY;x.gyro.y=0;x.gyro.z=10000;formatImu(&x,o);assert(!o[0][0]&&!o[1][0]&&!o[2][0]&&!o[3][0]&&!o[6][0]);assert(!strcmp(o[4],"-10000.00")&&!strcmp(o[8],"10000.00"));return 0;}\n'''
p=root/'tests/session/format_imu_test_generated.c'; exe=root/'tests/session/format_imu_test.exe';p.write_text(pre+s[a:b]+post)
subprocess.run(['C:/MinGW/bin/gcc.exe','-std=c11','-Wall','-Wextra','-Werror',str(p),'-o',str(exe)],check=True);subprocess.run([str(exe)],check=True);print('actual IMU formatter invalid/boundary test passed')
