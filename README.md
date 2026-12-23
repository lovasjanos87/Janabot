# Janabot

Közös ROS 2 Humble munkatér. A PC és a Raspberry Pi ugyanazt a main ágat használja, külön helyi klónnal. Mindkét gép saját build, install és log könyvtárat készít.

| Könyvtár | Tartalom |
| --- | --- |
| src/common/ | Közös kamera- és képfeldolgozó függőségek |
| src/pc/ | janabot_nav: navigáció, SLAM, EKF és joystick konfiguráció |
| src/pi/ | Új Raspberry Pi csomagok |
| src/bno085_uart, src/imu_9dof_lsm303_l3gd_serial | Meglévő IMU-meghajtók |
| src/janabot_power_control, src/diffdrive_arduino, src/ldlidar_ros2_ws | Tápvezérlés, hajtás és LiDAR |
| local/ | Gitből kizárt gépspecifikus fájlok |

Mindkét gép a teljes tárolót klónozza. A két gépen azonos a forrásfa, a fordítandó csomagokat a `scripts/build.sh` választja ki. A klón gyökerében futtasd a parancsokat. Kerüld a munkatéren belüli második klónt.

## Első beállítás

Saját felhasználó tulajdonában levő könyvtárba klónozz. A parancsok Bash és telepített ROS 2 Humble környezetet feltételeznek. A GITHUB_URL helyére a tároló címét írd.

```bash
git clone GITHUB_URL ~/Janabot2
cd ~/Janabot2
source /opt/ros/humble/setup.bash
```

A Pi-n inicializált rosdep és a soros kommunikációhoz python3-serial szükséges. A négy közös külső tároló forrása a src/common alatt része a projektnek; külön import nem szükséges. Az eredeti verziókat a src/common/UPSTREAM.repos rögzíti (csak dokumentáció).

```bash
rosdep update
rosdep install --from-paths src --ignore-src -r -y
bash scripts/build.sh pi --executor sequential
source install/setup.bash
```

A PC-n futtasd az alábbiakat.

```bash
rosdep install --from-paths src/common src/pc --ignore-src -r -y
bash scripts/build.sh pc
source install/setup.bash
```

## Az EKF önálló ellenőrzése

A Pi konténerében és a PC-n ugyanazt a ROS_DOMAIN_ID értéket használd (jelenleg 10).
Először a Pi-n indítsd a `ros2 launch diffdrive_arduino diffbot.launch_power.py` parancsot.
Amikor a hajtásvezérlő aktív, a PC-n egy új terminálban ellenőrizd a bemeneteket, majd indítsd a szűrőt.

```bash
cd ~/Janabot2
source /opt/ros/humble/setup.bash
source install/setup.bash
export ROS_DOMAIN_ID=10
ros2 topic echo /imu/data --once
ros2 topic echo /diffbot_base_controller/odom --once
ros2 run robot_localization ekf_node --ros-args -r __node:=ekf_filter_node --params-file "$PWD/src/pc/janabot_nav/config/ekf.yaml" -r /odometry/filtered:=/odom
```

A szűrő a BNO085 első orientációjához viszonyított irányszöget és a kerékodometria sebességeit használja.
Egy másik, azonos környezetű PC-s terminálban a `ros2 topic echo /odom --once` paranccsal nézd meg a kimenetet.
A `bringup_launch.py` és az `online_async_launch.py` saját EKF-et indít, ezért előtte állítsd le az önálló szűrőt.

## Napi munka

1. Módosítás előtt futtasd a git status és a git pull --ff-only parancsot.
2. Változtatás után a git add paranccsal jelöld ki az érintett fájlokat, majd ellenőrizd a git diff --cached kimenetét.
3. Mentsd a változást a git commit -m "Rövid leírás" paranccsal, majd futtasd a git push parancsot.
4. A másik gépen futtasd a git pull --ff-only parancsot, majd az adott gép fordítását. Új terminálban töltsd be az install/setup.bash fájlt. A már futó csomópontok külön újraindítást igényelnek.

Eltérő ágelőzmények esetén a frissítés megáll. A közös függőségek forrása is a Git-tároló része; ezeket a git pull frissíti.

## Módosított külső források

A következő két csomag helyi változata közvetlenül része a projektnek.

- [diffdrive_arduino](https://github.com/joshnewans/diffdrive_arduino/tree/e5eddd2982f4eda21a88835f98bb2ea59e59ab6a)
- [ldlidar_stl_ros2](https://github.com/ldrobotSensorTeam/ldlidar_stl_ros2/tree/bf668a89baf722a787dadc442860dcbf33a82f5a)

Az eredeti Pi-munkatérben a két korábbi Git-adatbázis a .git/original-repos alatt található. Ezek csak helyi mentések.

## PC import

A PC aktív `src` könyvtárából a `janabot_nav` a `src/pc` alá, az
`image_common`, `image_transport_plugins`, `ros2_v4l2_camera` és
`vision_opencv` a `src/common` alá került. Az upstream futtatási jogosultságokat
megtartottuk. A meglévő Pi-csomagok fájljai változatlanok.

Korábbi klón frissítésekor a régi `src/image_common`, `src/image_transport_plugins`,
`src/ros2_v4l2_camera` és `src/vision_opencv` könyvtárakat helyi módosításaik
ellenőrzése és mentése után helyezd a munkatéren kívülre: ugyanaz a csomag
nem szerepelhet kétszer. A build/install/log könyvtárakat gépenként újra kell készíteni.

A generált build/install/log, IDE-beállítások, belső Git-adatbázisok,
a `diffbot_save` mentés és a lakás térképei nem kerültek importálásra.
A saját térképeket a kizárt `src/pc/janabot_nav/maps` mappából a fordítás telepíti, ha jelen vannak. Alternatívaként használhatod a `local/maps` könyvtárat. Indításkor add meg
az abszolút útvonalukat a `map:=...` argumentummal. Az eredeti PC-munkatér
és térképei változatlanul megmaradtak.
