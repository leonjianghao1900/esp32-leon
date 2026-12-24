# HomeworkTimer · 松果小屋

一台运行在微雪 **ESP32-S3-Touch-LCD-3.49B** 上的学习计时器。语文、数学、英语和拉琴分别计时，学习时有像素宠物陪读。课表、闹钟、录音和宠物进度保存在设备上。

![松果小屋浏览器试玩动画](demo/PocketGrove.gif)

下载 [离线试玩页](demo/PocketGrove.html) 后用浏览器打开。演示把 25 分钟压缩为 5 秒，不会修改设备数据。

## 功能

- **学习和练琴**　每项可设 10–90 分钟，支持暂停、继续和周报。休息单独统计。
- **松果小屋**　点击名字切换橘猫、白兔和小龙。每只伙伴累计学习 25 分钟获得 10 金币，每两次奖励升一级。可以喂食、玩耍、洗澡或睡觉。
- **课程表**　周一至周五每天 0–10 节。手机可编辑整周课表，设备左右滑动切换日期。
- **时钟**　10 个闹钟分别设置重复日、音量和铃声。另有秒表和倒计时。
- **录音与铃声**　3 个录音位置，每条最长 10 分钟。支持回放、删除和 WAV 下载。3 个自定义铃声位置，每条最长 30 秒，也可选择内置铃声或现有录音。
- **联网**　连接 2.4 GHz Wi-Fi 后自动校时。可选配和风天气三日预报。

## 编译与安装

目标硬件为 ESP32-S3、16 MB Flash、8 MB OPI PSRAM、640 × 172 横屏。其他版本的屏幕和引脚可能不同。建议在 ESP-IDF 6.0.2 环境的终端中进入仓库根目录执行以下命令。首次构建需要联网下载组件。

```sh
python3 create_pin.py
idf.py set-target esp32s3
idf.py build
idf.py -p PORT flash monitor
```

将 PORT 换成实际串口。Windows 上可用 python 代替 python3。脚本会生成六位管理码，重复运行会保留原码。烧录后从「更多 → 课程表 → IP / PIN」查看。

升级前先备份已有数据。首次安装或分区布局变化时须核对 [分区表](partitions.csv)。应用区为 8 MB，录音区从 0x810000 开始。已有相同分区布局的设备可用 `idf.py -p PORT app-flash` 单独更新应用。不要用整片擦除来做日常更新。

## 手机管理

手机和设备连接同一个可信局域网。在浏览器输入设备显示的 HTTP 地址和 PIN 即可编辑课表。下载录音或上传铃声前，先在设备进入「更多 → 闹钟录音 → 录音 → 网页传输」，操作完关闭传输。网页使用明文 HTTP，请勿将端口开放到公网。

## 可选天气配置

把 [天气配置示例](main/weather_private.example.h) 复制为 `main/weather_private.h`，填入自己的 API Host、API Key 以及目标地点的纬度、经度，再进行编译。未设置凭据时其余功能可正常使用。

管理码和天气凭据会写进本地编译的固件。请勿公开私有头文件、编译产物、闪存备份或个人录音。

## 来源与许可

本项目基于 [doublemarkpro 的 HomeworkTimer](https://github.com/doublemarkpro/HomeworkTimer-ESP32-S3-Touch-LCD-3.49/tree/a9f9029b35edd1d3eadf66b3b24d596c17092cdb) 扩展，保留 [MIT 许可证与原作者声明](LICENSE)。新增课表字库由 Noto Sans CJK SC Medium 转换，见 [SIL Open Font License](main/course-font-license.txt)。清脆铃和机械铃为 Sound 生成的提示音。第三方组件遵循各自许可证。
