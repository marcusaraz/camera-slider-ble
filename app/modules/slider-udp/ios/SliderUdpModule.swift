import Darwin
import ExpoModulesCore

final class UdpException: GenericException<String> {
  override var reason: String { "UDP: \(param)" }
}

// Minimal UDP socket (BSD sockets): one socket bound to listenPort is used to receive status
// lines from the slider and to send commands to it.
public class SliderUdpModule: Module {
  private var fd: Int32 = -1
  private var readSource: DispatchSourceRead?
  private let queue = DispatchQueue(label: "SliderUdp")

  public func definition() -> ModuleDefinition {
    Name("SliderUdp")

    Events("onMessage")

    AsyncFunction("open") { (listenPort: Int) in
      try self.queue.sync { try self.openSocket(port: listenPort) }
    }

    AsyncFunction("send") { (host: String, port: Int, data: String) in
      try self.queue.sync { try self.sendData(host: host, port: port, base64: data) }
    }

    Function("close") {
      self.queue.sync { self.closeSocket() }
    }

    OnDestroy {
      self.queue.sync { self.closeSocket() }
    }
  }

  private func openSocket(port: Int) throws {
    closeSocket()
    let s = socket(AF_INET, SOCK_DGRAM, Int32(IPPROTO_UDP))
    guard s >= 0 else { throw UdpException(errorText("socket")) }

    var yes: Int32 = 1
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &yes, socklen_t(MemoryLayout<Int32>.size))
    setsockopt(s, SOL_SOCKET, SO_REUSEPORT, &yes, socklen_t(MemoryLayout<Int32>.size))

    var addr = makeAddress(port: port)
    addr.sin_addr = in_addr(s_addr: INADDR_ANY)
    let result = withUnsafePointer(to: &addr) {
      $0.withMemoryRebound(to: sockaddr.self, capacity: 1) {
        bind(s, $0, socklen_t(MemoryLayout<sockaddr_in>.size))
      }
    }
    if result != 0 {
      let message = errorText("bind")
      Darwin.close(s)
      throw UdpException(message)
    }

    let flags = fcntl(s, F_GETFL)
    _ = fcntl(s, F_SETFL, flags | O_NONBLOCK)

    fd = s
    let source = DispatchSource.makeReadSource(fileDescriptor: s, queue: queue)
    source.setEventHandler { [weak self] in self?.readAvailable(s) }
    source.setCancelHandler { Darwin.close(s) }
    readSource = source
    source.resume()
  }

  private func readAvailable(_ s: Int32) {
    var buffer = [UInt8](repeating: 0, count: 1500)
    while true {
      var from = sockaddr_in()
      var fromLength = socklen_t(MemoryLayout<sockaddr_in>.size)
      let count = buffer.withUnsafeMutableBytes { raw in
        withUnsafeMutablePointer(to: &from) {
          $0.withMemoryRebound(to: sockaddr.self, capacity: 1) {
            recvfrom(s, raw.baseAddress, raw.count, 0, $0, &fromLength)
          }
        }
      }
      if count <= 0 { break }

      var hostBuffer = [CChar](repeating: 0, count: Int(INET_ADDRSTRLEN))
      var ip = from.sin_addr
      inet_ntop(AF_INET, &ip, &hostBuffer, socklen_t(INET_ADDRSTRLEN))
      sendEvent("onMessage", [
        "data": Data(buffer[0..<count]).base64EncodedString(),
        "host": String(cString: hostBuffer),
        "port": Int(UInt16(bigEndian: from.sin_port)),
      ])
    }
  }

  private func sendData(host: String, port: Int, base64: String) throws {
    guard fd >= 0 else { throw UdpException("socket is not open") }
    guard let bytes = Data(base64Encoded: base64) else { throw UdpException("invalid data") }
    var addr = makeAddress(port: port)
    guard inet_pton(AF_INET, host, &addr.sin_addr) == 1 else { throw UdpException("invalid address \(host)") }
    let sent = bytes.withUnsafeBytes { raw in
      withUnsafePointer(to: &addr) {
        $0.withMemoryRebound(to: sockaddr.self, capacity: 1) {
          sendto(fd, raw.baseAddress, raw.count, 0, $0, socklen_t(MemoryLayout<sockaddr_in>.size))
        }
      }
    }
    if sent < 0 { throw UdpException(errorText("sendto")) }
  }

  private func closeSocket() {
    readSource?.cancel()  // the cancel handler closes the descriptor
    readSource = nil
    fd = -1
  }

  private func makeAddress(port: Int) -> sockaddr_in {
    var addr = sockaddr_in()
    addr.sin_len = UInt8(MemoryLayout<sockaddr_in>.size)
    addr.sin_family = sa_family_t(AF_INET)
    addr.sin_port = in_port_t(UInt16(port).bigEndian)
    return addr
  }

  private func errorText(_ call: String) -> String {
    "\(call) failed: \(String(cString: strerror(errno)))"
  }
}
