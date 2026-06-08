/*
 *
 * This copyrighted material is made available to anyone wishing to use,
 * modify, copy, or redistribute it subject to the terms and conditions
 * of the GNU General Public License v.2 or v.3.
 */

/* This plugin is compatible with munin-mainline version 2.0.17. */

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdarg.h>
#include <time.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>		/* ioctl */
#include "common.h"
#include "plugins.h"

#define MAX_STRING (4*1024)

/*
Copyright (c) 2012, Broadcom Europe Ltd
All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are met:
    * Redistributions of source code must retain the above copyright
      notice, this list of conditions and the following disclaimer.
    * Redistributions in binary form must reproduce the above copyright
      notice, this list of conditions and the following disclaimer in the
      documentation and/or other materials provided with the distribution.
    * Neither the name of the copyright holder nor the
      names of its contributors may be used to endorse or promote products
      derived from this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND
ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY
DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
(INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND
ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
(INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
*/


#define countof(x) (sizeof x/sizeof *x)

#define VCIO_IOC_MAGIC 100
#define IOCTL_MBOX_PROPERTY _IOWR(VCIO_IOC_MAGIC, 0, char *)

#define MAX_STRING (4*1024)

/*
 * use ioctl to send mbox property message
 */

static int mbox_property(int file_desc, void *buf)
{
    int ret_val = ioctl(file_desc, IOCTL_MBOX_PROPERTY, buf);

    //if (ret_val < 0) {
    //    printf("ioctl_set_msg failed:%d\n", ret_val);
    //}
    return ret_val;
}


static int mbox_open()
{
    int file_desc;
    const char *devices[] = {"/dev/vcio_gencmd", "/dev/vcio"};
    size_t i;
    // open a char device file used for communicating with kernel mbox driver
    // first try the more restrictive interface but fall back to full if unavailable
    for (i=0; i<countof(devices); i++)
    {
        file_desc = open(devices[i], 0);
        if (file_desc >= 0)
            return file_desc;
    }
    printf("Can't open device file: %s\n", devices[0]);
    return -1;
}

static void mbox_close(int file_desc) {
    close(file_desc);
}


#define GET_GENCMD_RESULT 0x00030080

static unsigned gencmd(int file_desc, const char *command, char *result, int result_len)
{
    int i=0;
    unsigned p[(MAX_STRING>>2) + 7];
    int len = strlen(command);
    // maximum length for command or response
    if (len + 1 >= MAX_STRING)
    {
        fprintf(stderr, "gencmd length too long : %d\n", len);
        return -1;
    }
    p[i++] = 0; // size
    p[i++] = 0x00000000; // process request

    p[i++] = GET_GENCMD_RESULT; // (the tag id)
    p[i++] = MAX_STRING;// buffer_len
    p[i++] = 0; // request_len (set to response length)
    p[i++] = 0; // error repsonse

    memcpy(p+i, command, len + 1);
    i += MAX_STRING >> 2;

    p[i++] = 0x00000000; // end tag
    p[0] = i*sizeof *p; // actual size

	int ret;
	ret = mbox_property(file_desc, p);
	if (ret < 0) {
		//printf("ioctl_set_msg failed:%d\n", ret_val);
		return ret;
	}
	// Safely copies up to result_len - 1 characters and guarantees a \0 at the end
	snprintf(result, result_len, "%s", (const char *)(p+6));

    return p[5];
}

int rpi_temp(int argc, char **argv)
{
    if (argc > 1) {
        if (!strcmp(argv[1], "config")) {
            puts("graph_title Pi Temperature\n"
                "graph_args --base 1000\n"
                "graph_vlabel Celsius\n"
                "graph_category sensors\n"
                "temp.label temp\n"
                "temp.type GAUGE\n"
                "temp.info Celsius.\n"
                "temp.colour 00ff00\n"
                "temp.warning 70\n"
                "temp.critical 75");
            print_warncrit("uptime");
            return 0;
        }
        if (!strcmp(argv[1], "autoconf")) {
            return writeyes();
        }
    }

    int mb = mbox_open();
	if (mb < 0) {
		return fail("Can't open any mbox devices");
	}
    const char command[] = "measure_temp";
    char result[MAX_STRING] = {0};
    char msg[MAX_STRING] = {0};

    int ret = gencmd(mb, command, result, sizeof result);
	if (ret) {
		snprintf(msg, MAX_STRING, "vc_gencmd_read_response returned %d\n", ret);
		return fail(msg);
	}
	if (ret < 0) {
		snprintf(msg, MAX_STRING, "ioctl_set_msg failed:%d\n", ret_val);
		return fail(msg);
	}
    mbox_close(mb);

    float temp;
    if (!sscanf(result, "temp=%f", &temp)) {
        snprintf(msg, MAX_STRING, "cannot read from %s", result);
        return fail(msg);
    }

    printf("temp.value %.2f\n", temp);
    return 0;
}

