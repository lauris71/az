#define __AZ_OS_OUTPUT_STREAM_C__

/*
 * A run-time type library
 *
 * Copyright (C) Lauris Kaplinski 2026
 */

#include <stdlib.h>

#include <az/extend.h>
#include <az/types.h>

#include <az/io/os-output-stream.h>

static void osostream_class_init (AZOSOutputStreamClass *klass);
static int64_t osostream_write (const AZOutputStreamImplementation *impl, AZOutputStream *inst, const void *data, uint64_t size);
static int osostream_close (const AZOutputStreamImplementation *impl, AZOutputStream *inst);
static int osostream_state (const AZOutputStreamImplementation *impl, AZOutputStream *inst);

unsigned int osostream_type = 0;
AZOSOutputStreamClass *osostream_class = NULL;

unsigned int
az_os_output_stream_get_type (void)
{
	unsigned int t = AZ_TYPE_READ(osostream_type);
	if (t) return t;
	AZ_TYPES_LOCK();
	if (!osostream_type) {
		az_register_type (&osostream_type, (const unsigned char *) "AZOSOutputStream", AZ_TYPE_BLOCK,
			sizeof (AZOSOutputStreamClass), sizeof (AZOSOutputStream), AZ_FLAG_FINAL, 1, 0,
			(void (*) (AZClass *)) osostream_class_init,
			NULL, NULL);
		/* Registration nested inside another class construction is deferred - force it */
		osostream_class = (AZOSOutputStreamClass *) az_type_get_class (osostream_type);
	}
	t = osostream_type;
	AZ_TYPES_UNLOCK();
	return t;
}

static void
osostream_class_init (AZOSOutputStreamClass *klass)
{
	az_class_declare_interface ((AZClass *) klass, 0, AZ_TYPE_OUTPUT_STREAM, ARIKKEI_OFFSET (AZOSOutputStreamClass, ostream_impl), 0);
	klass->ostream_impl.write = osostream_write;
	klass->ostream_impl.close = osostream_close;
	klass->ostream_impl.state = osostream_state;
}

static int64_t
osostream_write (const AZOutputStreamImplementation *impl, AZOutputStream *inst, const void *data, uint64_t size)
{
	AZOSOutputStream *osostream = (AZOSOutputStream *) inst;
	if (!osostream->file) return 0;
	size_t written = fwrite (data, 1, size, osostream->file);
	return (int64_t) written;
}

static int
osostream_close (const AZOutputStreamImplementation *impl, AZOutputStream *inst)
{
	AZOSOutputStream *osostream = (AZOSOutputStream *) inst;
	if (!osostream->file) return AZ_OK;
	FILE *file = osostream->file;
	osostream->file = NULL;
	return (fclose (file)) ? AZ_IO_ERROR : AZ_OK;
}

static int
osostream_state (const AZOutputStreamImplementation *impl, AZOutputStream *inst)
{
	AZOSOutputStream *osostream = (AZOSOutputStream *) inst;
	if (!osostream->file) return AZ_STREAM_STATE_CLOSED;
	if (ferror (osostream->file)) return AZ_IO_ERROR;
	return AZ_STREAM_STATE_OK;
}

AZOSOutputStream *
az_os_output_stream_new (FILE *file)
{
	AZOSOutputStream *osostream = (AZOSOutputStream *) az_instance_new(AZ_TYPE_OS_OUTPUT_STREAM);
	osostream->file = file;
	return osostream;
}
