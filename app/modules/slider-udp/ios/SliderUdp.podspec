Pod::Spec.new do |s|
  s.name           = 'SliderUdp'
  s.version        = '0.1.0'
  s.summary        = 'UDP socket for the camera slider app'
  s.description    = 'Minimal UDP socket (bind, receive, send) used to talk to the camera slider over Wi-Fi'
  s.author         = 'camera-slider-ble contributors'
  s.homepage       = 'https://github.com/marcusaraz/camera-slider-ble'
  s.license        = 'GPL-2.0'
  s.platforms      = { :ios => '16.4' }
  s.source         = { git: '' }
  s.static_framework = true

  s.dependency 'ExpoModulesCore'

  s.pod_target_xcconfig = {
    'DEFINES_MODULE' => 'YES',
  }

  s.source_files = "**/*.{h,m,mm,swift,hpp,cpp}"
end
