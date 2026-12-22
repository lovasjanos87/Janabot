# Janabot2

Közös ROS 2 Humble munkatér. A PC és a Raspberry Pi ugyanazt a main ágat használja, külön helyi klónnal. Mindkét gép saját build, install és log könyvtárat készít.

| Könyvtár | Tartalom |
| --- | --- |
| src/common/ | Mindkét gépen szükséges csomagok, például üzenetek |
| src/pc/ | PC-s csomagok, például RViz és teleoperáció |
| src/pi/ | Új Raspberry Pi csomagok |
| src/bno085_uart, src/imu_9dof_lsm303_l3gd_serial | Meglévő IMU-meghajtók |
| src/janabot_power_control, src/diffdrive_arduino, src/ldlidar_ros2_ws | Tápvezérlés, hajtás és LiDAR |
| local/ | Gitből kizárt gépspecifikus fájlok |

A meglévő Pi-csomagok útvonala megmaradt. A PC-ről a saját csomagkönyvtárakat a package.xml fájllal együtt másold át. A belső .git és a generált könyvtárak maradjanak ki. Egy csomagnév csak egyszer szerepeljen.

## Első beállítás

Saját felhasználó tulajdonában levő könyvtárba klónozz. A parancsok Bash és telepített ROS 2 Humble környezetet feltételeznek. A GITHUB_URL helyére a tároló címét írd.

```bash
git clone GITHUB_URL ~/Janabot2
cd ~/Janabot2
source /opt/ros/humble/setup.bash
```

A Pi-n telepített vcstool, inicializált rosdep és a soros kommunikációhoz python3-serial szükséges. Friss klónban futtasd az importot. A meglévő négy külső tárolót a dependencies.repos már a helyi verziójukon rögzíti.

```bash
vcs import src < dependencies.repos
rosdep update
rosdep install --from-paths src --ignore-src -r -y
bash scripts/build.sh pi --executor sequential
source install/setup.bash
```

A PC-n az első saját vagy közös csomag hozzáadása után futtasd az alábbiakat.

```bash
rosdep install --from-paths src/common src/pc --ignore-src -r -y
bash scripts/build.sh pc
source install/setup.bash
```

## Napi munka

1. Módosítás előtt futtasd a git status és a git pull --ff-only parancsot.
2. Változtatás után a git add paranccsal jelöld ki az érintett fájlokat, majd ellenőrizd a git diff --cached kimenetét.
3. Mentsd a változást a git commit -m "Rövid leírás" paranccsal, majd futtasd a git push parancsot.
4. A másik gépen futtasd a git pull --ff-only parancsot, majd az adott gép fordítását. Új terminálban töltsd be az install/setup.bash fájlt. A már futó csomópontok külön újraindítást igényelnek.

Eltérő ágelőzmények esetén a frissítés megáll. A dependencies.repos változásakor külön ellenőrizd a külső tárolók helyi módosításait és verzióit. A git pull ezeket nem frissíti.

## Módosított külső források

A következő két csomag helyi változata közvetlenül része a projektnek.

- [diffdrive_arduino](https://github.com/joshnewans/diffdrive_arduino/tree/e5eddd2982f4eda21a88835f98bb2ea59e59ab6a)
- [ldlidar_stl_ros2](https://github.com/ldrobotSensorTeam/ldlidar_stl_ros2/tree/bf668a89baf722a787dadc442860dcbf33a82f5a)

Az eredeti Pi-munkatérben a két korábbi Git-adatbázis a .git/original-repos alatt található. Ezek csak helyi mentések.
