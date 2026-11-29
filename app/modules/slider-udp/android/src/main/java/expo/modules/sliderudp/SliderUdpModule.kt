package expo.modules.sliderudp

import android.content.Context
import android.net.ConnectivityManager
import android.net.NetworkCapabilities
import android.util.Base64
import expo.modules.kotlin.exception.CodedException
import expo.modules.kotlin.modules.Module
import expo.modules.kotlin.modules.ModuleDefinition
import java.net.DatagramPacket
import java.net.DatagramSocket
import java.net.InetAddress
import java.net.InetSocketAddress
import kotlin.concurrent.thread

class UdpException(message: String) : CodedException("UDP: $message")

// Minimal UDP socket: one socket bound to listenPort is used to receive status lines from the
// slider and to send commands to it. The socket is bound to the Wi-Fi network, so commands reach
// the slider even when Android keeps mobile data as the default route (the slider's network has
// no internet).
class SliderUdpModule : Module() {
  @Volatile private var socket: DatagramSocket? = null

  override fun definition() = ModuleDefinition {
    Name("SliderUdp")

    Events("onMessage")

    AsyncFunction("open") { listenPort: Int ->
      closeSocket()
      val s = DatagramSocket(null)
      try {
        s.reuseAddress = true
        bindToWifi(s)
        s.bind(InetSocketAddress(listenPort))
      } catch (e: Exception) {
        s.close()
        throw UdpException("bind failed: ${e.message}")
      }
      socket = s
      thread(name = "SliderUdp", isDaemon = true) { receiveLoop(s) }
    }

    AsyncFunction("send") { host: String, port: Int, data: String ->
      val s = socket ?: throw UdpException("socket is not open")
      val bytes = Base64.decode(data, Base64.DEFAULT)
      try {
        s.send(DatagramPacket(bytes, bytes.size, InetAddress.getByName(host), port))
      } catch (e: Exception) {
        throw UdpException("send failed: ${e.message}")
      }
    }

    Function("close") {
      closeSocket()
    }

    OnDestroy {
      closeSocket()
    }
  }

  private fun receiveLoop(s: DatagramSocket) {
    val buffer = ByteArray(1500)
    while (!s.isClosed) {
      try {
        val packet = DatagramPacket(buffer, buffer.size)
        s.receive(packet)
        sendEvent(
          "onMessage",
          mapOf(
            "data" to Base64.encodeToString(packet.data, packet.offset, packet.length, Base64.NO_WRAP),
            "host" to (packet.address?.hostAddress ?: ""),
            "port" to packet.port
          )
        )
      } catch (e: Exception) {
        if (s.isClosed) break
      }
    }
  }

  @Suppress("DEPRECATION")
  private fun bindToWifi(s: DatagramSocket) {
    val context = appContext.reactContext ?: return
    val cm = context.getSystemService(Context.CONNECTIVITY_SERVICE) as? ConnectivityManager ?: return
    val wifi = cm.allNetworks.firstOrNull {
      cm.getNetworkCapabilities(it)?.hasTransport(NetworkCapabilities.TRANSPORT_WIFI) == true
    } ?: return
    try {
      wifi.bindSocket(s)
    } catch (_: Exception) {
      // Not fatal: fall back to the default route
    }
  }

  private fun closeSocket() {
    socket?.close()
    socket = null
  }
}
