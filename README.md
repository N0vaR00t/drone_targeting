<h1>Модульна система донаведення для скиду боєприпасу з дрона-коптера, побудована на C++.</h1>

<p>У мережі працюють чотири вузли:</p>  

Сервер --> Адаптер <--> Проксі <--> Клієнт  

Сервер підʼєднаний до адаптера ядра через TCP:7000. 

Адаптер та проксі поєднані UPD:9000. Проксі пересилає датаграми адаптеру, імітуючи нестабільний канал.  

Клієнт та проксі поєднані UPD:9500, клієнт перевіряє відповіді.  

Вузли знаходять один одного за іменами. Для локального запуску працюють на одному комп'ютері.

<p>У мережі працюють чотири вузли:</p>  

Сервер --> Адаптер <--> Проксі <--> Клієнт  

Сервер підʼєднаний до адаптера ядра через TCP:7000. 

Адаптер та проксі поєднані UPD:9000. Проксі пересилає датаграми адаптеру, імітуючи нестабільний канал.  

Клієнт та проксі поєднані UPD:9500, клієнт перевіряє відповіді.  

Вузли знаходять один одного за іменами. Для локального запуску працюють на одному комп'ютері.

<h2>Борт на ROS 2</h2>

<p>
  У <code>ros2/</code> є інтерфейси, генератор сценаріїв і адаптер.
  Адаптер використовує спільну логіку проєкту.
</p>

<h3>Збірка і запуск:</h3>
<pre><code>docker compose build onboard
docker compose up -d</code></pre>

<h4>Операторський застосунок і перевірки:</h4>

<p>У першому терміналі запустіть операторський застосунок:</p>
<pre><code>./build/operator_console/operator_console --host 127.0.0.1 --port 9500</code></pre>

<p>У другому терміналі виконайте перевірку відновлення зв’язку:</p>
<pre><code>docker compose stop proxy
docker compose start proxy
docker compose restart onboard</code></pre>

<ul>
  <li><code>docker compose stop proxy</code> зупиняє проксі, перериваючи зв’язок застосунку з бортом.</li>
  <li><code>docker compose start proxy</code> запускає проксі знову; застосунок має відновити зв’язок і продовжити роботу.</li>
  <li><code>docker compose restart onboard</code> перезапускає ROS-борт. Генератор і адаптер запускаються заново, а номер сценарію продовжується зі збереженого стану.</li>
</ul>

<h2>Формат вводу:</h2>  

**Для вводу через інтерфейс дивитись в секції "Інтерфейс на Qt".**

Перша команда в терміналі для компіляції - g++ -std=c++17 -Wall -Wextra main.cpp -o drop_calc

<h3>Приклад 1 — запуск на одному файлі через аргументи:</h3>
./drop_calc --input-file scenario.txt --output-file result.txt --trajectory hover|forward - Порядок аргументів не фіксований, модель траєкторії за замовчуванням
hover.

<h3>Приклад 2 — пакетна обробка теки - використовує run-all.sh:</h3>  

./run-all.sh 

<h3>Приклад 3 — запуск у контейнері - використовує Dockerfile:</h3>
  
docker build -t drop-calc .  
docker run --rm drop-calc

<h3>Запуск у мережі контейнерів:</h3>  

docker compose up --build --abort-on-container-exit --exit-code-from client  

**журнал одного вузла**:  
docker compose logs adapter  

**перевірка перепідключення адаптера**:  
docker compose restart server  

**зупинити й видалити том зі станом сервера**:  
docker compose down -v  

Успіх — останній рядок клієнта client: OK і код завершення 0.

<h3>Тестова збірка:</h3>  

<h4>Під час першої конфігурації CMake завантажить GoogleTest.</h4>

**увесь набір**:  
ctest --test-dir build-debug --output-on-failure  

**лише регресійна частина**:  
ctest --test-dir build-debug -R Regression  

**перелік без запуску**:  
./build-debug/drop_core_tests --gtest_list_tests  

**незалежність від порядку**:  
./build-debug/drop_core_tests --gtest_shuffle     

<h3>Інтерфейс на Qt</h3>  

Інтерфейс на QML. Лінкується до бібліотеки ядра й викликає її напряму. Дані вводяться вручну через поля інтерфейсу.  

**запуск без дисплея (контейнер, SSH)**:  
QT_QPA_PLATFORM=offscreen QT_QUICK_CONTROLS_STYLE=Basic ./build/drop_test_app  

**запуск з дисплеєм**:  
cmake --build build --target drop_test_app && ./build/drop_test_app  

**запуск збірки без qml**  
cmake -S . -B build-noqt -DCMAKE_DISABLE_FIND_PACKAGE_Qt6=ON && cmake --build build-noqt -j

<h4>Діагностика</h4>
cmake -S . -B build/sanitizers \
  -DCMAKE_BUILD_TYPE=Debug \
  -DENABLE_SANITIZERS=ON
cmake --build build/sanitizers

<h3>Склад набору тестів</h3>

**Юніт-тести** перевіряють розбір коректного сценарію та обробку помилок
  (коректний / порожній / пошкоджений), моделі траєкторії, вибір рішення з тайбрейками та формування виводу.
  
**Регресійні тести** порівнюють поєднання «сценарій × модель» і порівнює з заданими результатами в expected/. Для кожного сценарію перевіряються обидві моделі: Hover і Forward.


<h2>Формат виводу:</h2>

<h3>Приклад 1 — запуск на одному файлі через аргументи:</h3>
Один output-file 

<h3>Приклад 2 — пакетна обробка теки - використовує run-all.sh :</h3> 

input/mission-a.txt → output/mission-a-result.txt  
input/mission-b.txt → output/mission-b-result.txt

<h3>Приклад 3 — запуск у контейнері - використовує Dockerfile:</h3>  

Вивід по всім файлам в теці Input;  
Друк результатів в терміналі;  
Для збереження в теці Output виклик: docker run --rm -v "$(pwd)/output:/app/output" drop-calc

<h3>Потік виводу (stdout) у терміналі:</h3> 

Програма друкує рядок з тривалістю розрахунку в мікросекундах: elapsed_us <ціле число>

<h2>Приклад роботи:</h2>

<h3>При вхідних даних:</h3>  

120.0  
5.0 0.0  
4  
300.0 400.0 20 LOGISTICS  
300.0 450.0 15 PERSONNEL  
260.0 380.0 15 PERSONNEL  
340.0 380.0 15 PERSONNEL  

Де:  

altitude_m  
wind_x wind_y  
count  
x y hp type ← рядок цілі, повторюється count разів 

<h3>Отримуємо результат:</h3>  

300.00 400.00  
275.27 400.00  
Frag  
4 50 35 15  

Де:  

impact_x impact_y ← краща точка влучання  
release_x release_y ← точка скиду з урахуванням вітру  
<назва боєприпасу> ← Frag / HE / HEAT  
destroyed value_sum price net

## Діаграма класів  

```mermaid
classDiagram
    class TargetType {
        <<enumeration>>
        PERSONNEL
        LOGISTICS
        APC
        TANK
        RADAR
    }

    class WeaponType {
        <<enumeration>>
        Frag
        HE
        HEAT
    }

    class Vector2D {
        -double x
        -double y
        +getX() double
        +getY() double
        +distanceTo() double
    }

    class Target {
        -TargetType type
        -Vector2D position
        -double hp
        -double value
    }

    class Weapon {
        -WeaponType type
        -double radius
        -double damage
        -int price
    }

    class TargetWeaponSelector {
        +select() SelectionResult
    }

    class TargetTypeBool {
        +getTargetType() bool
    }

    class ITrajectorySource {
        <<interface>>
        +calculateReleasePoint() Vector2D
    }

    class HoverTrajectory {
        -fallTime() double
        +calculateReleasePoint() Vector2D
    }

    class ForwardThrowTrajectory {
        -Vector2D drone_velocity
        +calculateReleasePoint() Vector2D
    }

    Target --> TargetType
    Target *-- Vector2D
    Weapon --> WeaponType

    TargetWeaponSelector ..> Target
    TargetWeaponSelector ..> Weapon

    TargetTypeBool ..> TargetType

    HoverTrajectory --|> ITrajectorySource
    ForwardThrowTrajectory --|> ITrajectorySource

    ITrajectorySource ..> Vector2D
    ForwardThrowTrajectory *-- Vector2D
```
<h3>O-нотація</h3>

Складність підбору комбінації цілей та зброї - O(n² × m). Наразі кількість типів зброї фіксована, тому складність становить O(n²). Часова складність -- O(n² × m), або O(n²), бо перевірка для кожної пари цілей виконується за сталий час на фіксовану кількість типів зброї.
