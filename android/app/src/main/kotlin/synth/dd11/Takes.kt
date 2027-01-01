package synth.dd11

import android.content.ContentValues
import android.content.Context
import android.media.MediaCodec
import android.media.MediaCodecInfo
import android.media.MediaFormat
import android.media.MediaMuxer
import android.net.Uri
import android.provider.MediaStore
import java.io.File
import java.io.FileDescriptor
import java.time.LocalDateTime
import java.time.format.DateTimeFormatter

/** Turns a finished recording into an .m4a in Music/DD11 Synth. */
object Takes {
    fun save(context: Context, pcm: File, rate: Int): Uri {
        val name = "DD11 " + LocalDateTime.now().format(DateTimeFormatter.ofPattern("yyyy-MM-dd HH.mm.ss"))
        val values = ContentValues().apply {
            put(MediaStore.Audio.Media.DISPLAY_NAME, "$name.m4a")
            put(MediaStore.Audio.Media.TITLE, name)
            put(MediaStore.Audio.Media.MIME_TYPE, "audio/mp4")
            put(MediaStore.Audio.Media.RELATIVE_PATH, "Music/DD11 Synth")
            put(MediaStore.Audio.Media.IS_PENDING, 1)
        }
        val uri = context.contentResolver.insert(MediaStore.Audio.Media.EXTERNAL_CONTENT_URI, values)!!
        try {
            context.contentResolver.openFileDescriptor(uri, "rw")!!.use { encode(pcm, rate, it.fileDescriptor) }
        } catch (e: Exception) {
            context.contentResolver.delete(uri, null, null)
            throw e
        }
        context.contentResolver.update(uri, ContentValues().apply { put(MediaStore.Audio.Media.IS_PENDING, 0) }, null, null)
        return uri
    }

    private fun encode(pcm: File, rate: Int, out: FileDescriptor) {
        val format = MediaFormat.createAudioFormat(MediaFormat.MIMETYPE_AUDIO_AAC, rate, 1).apply {
            setInteger(MediaFormat.KEY_AAC_PROFILE, MediaCodecInfo.CodecProfileLevel.AACObjectLC)
            setInteger(MediaFormat.KEY_BIT_RATE, 160_000)
        }
        val codec = MediaCodec.createEncoderByType(MediaFormat.MIMETYPE_AUDIO_AAC)
        val muxer = MediaMuxer(out, MediaMuxer.OutputFormat.MUXER_OUTPUT_MPEG_4)
        codec.configure(format, null, null, MediaCodec.CONFIGURE_FLAG_ENCODE)
        codec.start()
        try {
            pcm.inputStream().channel.use { input ->
                val info = MediaCodec.BufferInfo()
                var frames = 0L
                var fed = false
                var track = -1
                while (true) {
                    val i = if (fed) -1 else codec.dequeueInputBuffer(10_000)
                    if (i >= 0) {
                        val n = input.read(codec.getInputBuffer(i)!!).coerceAtLeast(0)
                        fed = n == 0
                        codec.queueInputBuffer(i, 0, n, frames * 1_000_000 / rate, if (fed) MediaCodec.BUFFER_FLAG_END_OF_STREAM else 0)
                        frames += n / 2
                    }
                    val o = codec.dequeueOutputBuffer(info, 10_000)
                    if (o == MediaCodec.INFO_OUTPUT_FORMAT_CHANGED) {
                        track = muxer.addTrack(codec.outputFormat)
                        muxer.start()
                    }
                    if (o < 0) continue
                    if (info.size > 0 && info.flags and MediaCodec.BUFFER_FLAG_CODEC_CONFIG == 0) muxer.writeSampleData(track, codec.getOutputBuffer(o)!!, info)
                    codec.releaseOutputBuffer(o, false)
                    if (info.flags and MediaCodec.BUFFER_FLAG_END_OF_STREAM != 0) break
                }
            }
            muxer.stop()
        } finally {
            codec.release()
            muxer.release()
        }
    }
}
