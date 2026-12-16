#include <stdint.h>
#include <stdio.h>
#include <math.h>
#include <string.h>
#include <assert.h>
typedef struct {float x,y,z;} V; typedef struct {float roll,pitch,heading;V accel,gyro;uint8_t tiltValid,headingValid,accelValid,gyroValid;} IMU_Data;
static void formatImu(const IMU_Data *imu, char values[9][10])
{
    const float readings[] = {imu->roll, imu->pitch, imu->heading,
        imu->accel.x, imu->accel.y, imu->accel.z, imu->gyro.x, imu->gyro.y, imu->gyro.z};
    const uint8_t valid[] = {imu->tiltValid, imu->tiltValid, imu->headingValid,
        imu->accelValid, imu->accelValid, imu->accelValid,
        imu->gyroValid, imu->gyroValid, imu->gyroValid};
    static const float low[] = {-180.0f, -90.0f, 0.0f, -10000.0f, -10000.0f, -10000.0f, -10000.0f, -10000.0f, -10000.0f};
    static const float high[] = {180.0f, 90.0f, 360.0f, 10000.0f, 10000.0f, 10000.0f, 10000.0f, 10000.0f, 10000.0f};
    for (unsigned i = 0; i < 9; ++i)
    {
        values[i][0] = '\0';
        if (valid[i] && isfinite(readings[i]) && readings[i] >= low[i] && readings[i] <= high[i])
        {
            // Roll and pitch use one decimal so the full VITAL packet fits.
            int decimals = i < 2U ? 1 : 2;
            int length = snprintf(values[i], sizeof(values[i]), "%.*f", decimals, (double)readings[i]);
            if (length < 0 || (size_t)length >= sizeof(values[i]))
                values[i][0] = '\0';
        }
    }
}


int main(void){char o[9][10];IMU_Data x={0};x.tiltValid=x.headingValid=x.accelValid=x.gyroValid=1;x.roll=181;x.pitch=NAN;x.heading=-1;x.accel.x=10001;x.accel.y=-10000;x.accel.z=1;x.gyro.x=INFINITY;x.gyro.y=0;x.gyro.z=10000;formatImu(&x,o);assert(!o[0][0]&&!o[1][0]&&!o[2][0]&&!o[3][0]&&!o[6][0]);assert(!strcmp(o[4],"-10000.00")&&!strcmp(o[8],"10000.00"));return 0;}
