智能信息采集系统

### 本机网络配置

可将 include/DeviceNetwork.example.h 复制为被 Git 忽略的
include/DeviceNetwork.local.h，并填写设备自己的连接信息。公开构建使用空模板。
设备已保存 Wi-Fi 时可继续使用已保存的配置。私有头文件和使用它编译的固件仅供本机设备使用。

启用 MQTT 的设备需要在私有配置中填写主机名、主题和服务端的根证书，使用 TLS 端口。
Wi-Fi 和 MQTT 口令请在各自的服务或设备管理界面轮换。
