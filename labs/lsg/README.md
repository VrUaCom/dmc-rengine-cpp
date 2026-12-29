# Rengine Living Surface Genome Prototype v0

Experimental C++23/Vulkan lab. It is deliberately isolated from the canonical DMC reverse-engineering core.

## Current executable slice

The prototype now establishes the deterministic LSG contract and one shared Windows/Android Vulkan rendering lane:

- `LSG0` little-endian binary genome with version, generator revision, size and CRC32.
- generator revision `3` is the current Human DNA authoring revision. Revision `2` remains an explicit migration input with neutral Face DNA; revision `1` is rejected instead of silently producing a different identity/surface.
- strict `lsg_compile <profile.lsg.json> <profile.lsg>` authoring path with range checking, unknown-field rejection, uint64 seed parsing and post-encode binary self-verification.
- three checked-in development JSON profiles compile to compact canonical binary genomes; generated microdetail remains zero bytes on disk. Male Base and Female Base own the two shared carriers; Character 2 (**Ada**) references the Female carrier and adds only her own Human/Face/Skin DNA. No duplicate Ada body/eye carrier is packaged.
- shared PCG-style integer hash contract in C++ and GLSL. The 64-bit genome seed is folded deterministically into the 32-bit Vulkan seed key so the high half is not silently discarded.
- shared `SkinPhenotype` decoder consumes Skin/MicroDetail/Physiology DNA for every profile; semantic `BodyRegion` labels no longer phase-shift procedural noise or create material seams.
- stable object-space cell/Worley-like pore field with deterministic position, radius, depth and orientation bias; no pore texture is stored on disk.
- pixel-footprint detail scheduler (`MACRO`, `MESO`, `MICRO`, `MICRO_HIGH`) driven from world/object-space derivatives rather than camera distance alone.
- band-limited meso variation, roughness response and low-frequency vascular variation.
- shared skin material library: pigment transport (melanin/haemoglobin/carotene), surface coat/oil/hydration, pores/follicles/freckles/wrinkles, physiology response, dielectric GGX and bounded real-time subsurface transport. The active GPU skin state is one 80-byte UBO shared by the renderer path; there are no per-character skin shader binaries.
- interactive perspective camera with full-body, portrait and extreme-close-up presets.
- continuous `AnatomicalField` deformation replaces hard per-region geometric scaling. `BodyRegion` remains semantic input for surface rules but no longer creates discontinuous geometry transforms at region boundaries.
- `limb_length` changes leg/torso and arm proportion at constant height, `neck` lifts the head, `resting_pulse` sets the breathing rate together with the physiology preset, and `identity_seed` offsets the idle clock. The body and eye shaders share one `shaders/anatomy.glsl` implementation.
- Android surface pre-rotation keeps swapchain/native extent separate from the logical camera extent; camera aspect is computed from the logical orientation instead of the pre-rotated swapchain dimensions.
- diagnostic renderer modes: `GENOME_PERSPECTIVE`, `RAW_PERSPECTIVE`, and `RAW_ORTHOGRAPHIC`.
- runtime diagnostics expose window, swapchain and logical extents, surface rotation, aspect, FOV, near/far planes, camera distance and estimated GPU bytes. Android and Windows viewers emit periodic FPS/CPU-frame telemetry to Logcat/stdout.
- `lsg_mesh_audit` validates continuous deformation on the same pinned Base Human RMS0 used by CI. The current pinned asset reports max edge stretch 1.20954x for Character 0 and 1.05174x for Character 1, with zero edges above 1.25x/1.50x.
- physiology presets (Normal, Exercise, Cold, Hot) feed the same SkinPhenotype path on CPU and GPU; genome perfusion/sweat/temperature biases remain profile data rather than shader variants.
- Android `NativeActivity`, arm64-v8a only, thin shell; rendering/character logic remains native C++.
- Vulkan 1.2 device gate and one rendering core for Windows and Android.

The repository intentionally does not claim final hyperrealism, GPU timing, shimmer acceptance, or complete human/eye rendering until those are measured on final licensed base assets and physical devices.

## Живе тіло: кістки, м'язи, жир і шкіра як формули (прототип)

`living_body.hpp` рахує тіло з таблиці, а не з готових форм. Зараз є одна таблиця: ліва половина таза, стегно й гомілка, 23 м'язи та 6 кісток (`src/living_leg.cpp`). Прототип ще не під'єднано до інспектора ASG і Vulkan.

- **Кістка** - одна гладка функція простору: відстань до поверхні, записана кубічним B-сплайном. Вона задає форму, об'єм і напрям від кістки в будь-якій точці, тому отвори таза й хребців не потребують окремих правил. У форматі LSB1 є всі 182 кістки обох скелетів: `body/ada.bones` і `body/male.bones`. Їх робить `body/make_bones.py` з повного скану (`skeleton.json` дає лише місце кістки), там же описано файл.
- **Шарнір** (`Hinge`) - проміжні точки м'яза біля суглоба беруть частку його кута, тому м'яз огинає суглоб дугою.
- **Полігони** додає `refine` лише у вказаних місцях (`Body::fine`): сідниця, пах, підколінна ямка. Нові вершини йдуть за двома батьківськими, тож працюють у будь-якій позі.
- **М'яз** - шлях між точками на кістках і сталий об'єм: коротший стає товщим. `pack` заповнює ними місце під шкірою, залишаючи шар жиру.
- **Фасція** - спільна поверхня двох сусідів, за яку жоден не виходить.
- **Жир** - шар між м'язами і шкірою. Він заповнює борозни між м'язами: що товщий шар, то м'якший рельєф.
- **Шкіра** натягується поверх жиру. Вона пружна: сусідні точки розходяться лише до межі, тому не рветься на складки.
- **Гени** (`living_genome.hpp`) - одна таблиця всього, що можна змінити в живому тілі: 461 ген кісток, м'язів, жиру, шкіри, форм, фізики тканин і дихання. Ген має постійний номер, шар, частину тіла, рису, одиницю та ціну: видно в наступному кадрі чи тіло треба пакувати заново. Вид (`Species`) задає норму й межі, `Genome` зберігає лише відмінне від норми, а `express()` дає все, що треба `Figure`, `Breath` і `Solver`. М'язи та жир зліва і справа можуть різнитися.
- **Рядок ДНК** - `Genome::strand()` і `Genome::read()`, літери A, C, G, T: 16 для звичайного тіла, далі 8-16 на кожну зміну. Записано номер гена, а не місце, тому нові гени не ламають старих рядків. Номери в `living_genome.hpp` і `src/muscle_genes.inc` не можна змінювати чи використовувати вдруге.
- **Один вхід** (`living.hpp`): `grow()` робить тіло з генома, `Living::frame()` - один кадр із руху. Порядок шарів записано лише в `src/living.cpp`.

```cpp
const auto stock = std::make_shared<const Stock>(read_scan(json, bones, weights));   // раз на вид, спільне для всіх тіл
auto body = grow(stock, genome);
const Frame now = body.frame({.joints = rig, .breath = Breathing{depth, effort}, .dt = dt});   // шкіра, м'язи, кістки; діє до наступного кадру
body.change(other);                          // те саме тіло з іншим геномом: одразу або з новим пакуванням, залежно від гена
```

  `dt = 0` - нерухомий знімок без пам'яті про минуле. `rest()` забуває минулі кадри після стрибка камери чи місця. Рух від чужого тіла, чужий вид і скан, у якому шкіра не збігається з вагами, дають помилку.
- **Чоловік і жінка** (`mould.hpp`): таблицю м'язів написано один раз, у мірах жіночого скана. `Mould` - 182 гладкі відображення, по одному на кістку, знайдені за двома копіями одного скелета (`body/make_mould.py`). Кістки, шляхи м'язів, суглоби й запаси жиру переходять через них, а місце в м'якоті йде за найближчими кістками й шкірою: `Stock(жінка, mould, male.json, 6)`. Кістки виходять на 0,1 мм від виміряних (`body/male.bones`, лише для перевірки). Пози й шкіра чоловіка зсунуті вперед на `mould.away()`.
- **Шкіра над плечем** не сідає на кістку: `JointSkin::flesh()` лишає їй товщину, яку м'якоть мала в спокої.
- **Рівні** `full`, `reduced`, `coarse`, `skinning` вибирає `level_for` за розміром на екрані.

Обмеження: задні краї складок у паху та під коліном заходять в інший бік тіла, бо шкіра ще не стикається сама з собою. Перевірка перетинів у тестах бере центр і радіус м'яза, а не готову сітку. Рівень `full` ще повільний для гри. Інерції та дихання немає. Кістки походять з BodyParts3D, CC BY 4.0: `asg/skeleton.LICENSE.md`.

### Кістки як форма: довжина й товщина ніг і рук

`bone_shape.hpp` міняє стегно, гомілку, плече й передпліччя (`Limbs`, по одному `BoneGene` на кожну ланку): довжина, товщина, для стегна ще й ширина коліна. Кожна зміна - перетворення простору, яке можна обернути назад. Через нього проходять кістка, кінці м'язів, суглоб нижче, жир і шкіра, тому нічого не відривається. На гомілці й передпліччі дві кістки: кожна товщає навколо своєї осі, а довшають вони разом.

- Порядок: `Figure(тіло, Limbs)`, потім `body()` і `skin()`, `whole_body_skin` з `places()` і звичайною шкірою, `pack`. Для кожної пози після `whole_body_poses` викликати `repose`.
- М'яз стає довшим, а його товщина лишається, тому об'єм росте разом із довжиною.
- Кінці м'язів на цих кістках стоять на поверхні кістки. Під час підгонки до шкіри кінець може зсунутися щонайбільше на 4 мм. `grips` показує, на яку кістку спирається кожен м'яз.
- `Sizes` (`bone_sizes.hpp`) дає власний розмір кожній кістці (`bone_kinds()`), а також голові, щелепі, плечовому поясу, кистям і стопам як цілому. Для кістки це точне перетворення, яке можна повернути назад; м'які тканини йдуть за найближчими кістками.
- `LongBone::brief` - коротка формула стегна: 374 числа замість 12896. Стовбур збігається зі сканом на 98-99%, головка й коліно на 73-81%. Поки що це проба, тіло працює з повною формулою.
- Обмеження: ліва й права сторони однакові. Після зміни кістки тіло треба пакувати заново.

### Кістки як форма: хребет, ребра й таз

`Limbs::trunk` (`TrunkGenes`) задає довжину попереку, грудей і шиї, ширину й глибину грудної клітки та ширину таза, кожне від 75% до 130%.

- `Trunk` - одне плавне перетворення для всіх кісток тулуба. Хребет лишається на місці й дає довжини, ребра розходяться навколо нього. Сусідні кістки проходять через ту саму формулу, тому хребці, ребра, хрящі й груднина не роз'єднуються.
- Руки, ноги й голова не міняють форми, а їдуть за своїм суглобом. Ширший таз ставить ноги ширше, ширша грудна клітка розводить плечі.
- Кожен суглоб хребта зберігає свій кут, тому пози працюють і на зміненому тілі. `Breath` читає розміри з кісток, тож дихають усі статури.
- Тести: 160 кінців м'язів сходять зі своєї кістки щонайбільше на 0,4 мм. Дві статури стоять, роблять випад і глибоко дихають, і за шкіру нічого не виходить.
- Обмеження: вигини хребта, нахил таза й кількість хребців та ребер поки сталі.

### Прес і міжреберні м'язи

- Прямий м'яз живота - чотири черевця в ряд, по два стовпчики з кожного боку. `Muscle::row` робить із ряду один ланцюг: перемички ковзають, тому всі черевця скорочуються однаково.
- `Muscle::flat` - плаский лист: м'яз не товщий за це число впоперек стінки живота, а вшир росте до сусіда. Так зроблено прямий, косі й поперечний.
- Верхнє черевце лежить на реберних хрящах, тому тонше за інші (6 мм), і жиру над ним менше.
- Міжреберні - зовнішній і внутрішній шари в кожному з 11 проміжків (`between_ribs` у `rib_cage.cpp`). Шлях рахується з формул самих ребер. Смуга йде вздовж проміжку, а не навскіс, як справжні волокна, і рухається з верхнім ребром.

### Дихання

`breath.hpp`. `Breath(тіло після pack)` рахує рух для глибокого вдиху, а `at(глибина)` дає його для будь-якої миті: 0 - видих, близько .25 - спокійне дихання, 1 - глибоке.

- Кожне ребро обертається навколо своєї шийки біля хребта. Верхні ребра піднімають груднину вгору й уперед, нижні розходяться вбоки. Хрящі й ключиці тримаються обох своїх кінців.
- Діафрагма - купол із восьми плоских листків з кожного боку (`Muscle::dome`) і двох ніжок уздовж хребта. Вона опускається рівно настільки, скільки місця їй дає живіт. `BreathGenes` окремо задає, наскільки дихають груди й живіт.
- М'язи й шкіра беруть рух від найближчих кісток. Руки, ноги й голова не дихають.
- Порядок у кадрі: `JointSkin::pose(пози, шкіра, reach, глибина)`, `Solver::move(at(глибина))`, далі `solve` з `tension(глибина, зусилля)` і решта, як завжди. Дихання додається до будь-якої пози.
- `breath_curve(фаза)` - скільки повітря в легенях за один цикл. Фазу веде `advance_breath`.
- Глибокий вдих збільшує тіло на 1,8 л, спокійний на 0,4 л.
- Обмеження: лопатки стоять, легень як тіла немає, між листками діафрагми є щілини, а в глибокому вдиху її середина нерівна.

### Перегляд скелета у браузері

`bone_view/index.html` малює самі кістки, без м'язів і шкіри. Файл відкривається просто з диска, поруч має лежати `bones.js`.

- Зблизька відеокарта шукає поверхню прямо у формулі для кожної точки екрана. Промінь стартує з тонкої оболонки навколо кістки, тому йому лишається кілька кроків.
- Здалеку малюється сітка, яку сторінка сама будує з тієї ж формули під час запуску, а ще далі - вдвічі грубіша. Межа залежить від того, скільки точок екрана займає одна клітинка формули.
- Права кістка бере числа лівої. Те, що поза кадром, не малюється, а ближчі кістки йдуть першими.
- `bones.js` робить `lsg_bone_view asg/ada.json body/ada.bones body/ada.weights asg/skeleton.json > bone_view/bones.js`. Пози рахує той самий код, що й для всього тіла.
- `node bone_view/check.mjs` перевіряє сторінку у Chromium (потрібен Playwright).

Вкладка «Пропорції» міняє довжину й товщину стегна, гомілки, плеча й передпліччя, а також хребет, ребра й таз тими самими перетвореннями, що й `LongBone` і `Trunk`. Поки палець на повзунку, рухаються лише точки сітки. Щойно він зупинився, для кістки рахується нова формула. У тулуба таких формул 53, тому вони рахуються по кілька за кадр. `check.mjs` звіряє з рушієм об'єми, а для тулуба - місця кісток у випаді. Кнопки «Дихання» рухають ребра так само, як `Breath`.

### Все тіло: згини, напруга, сидіння, тряска

`whole_body()` - таблиця на все тіло: 644 м'язи й пучки, 8 зв'язок колін, стінка грудної клітки і всі кістки скелета. Права половина - дзеркало лівої. Великі м'язи - у `living_table.cpp` і `living_leg.cpp`, глибокі - у `living_deep.cpp`, найдрібніші (очі, вуха, піднебіння, глотка, гортань, м'язи між сусідніми хребцями, тазове дно, решта кисті й стопи) - у `living_small.cpp`.

- `scalp`: м'язи голови й обличчя - плоскі листи між кісткою (або порожниною рота) і шкірою. Число каже, на якій частці цього проміжку лежить лист.
- `slack`: на скільки міліметрів пакування може посунути задану лінію. У роті й горлі 0, біля ока лінії не рухаються зовсім.
- `rides`: м'язи до 3 см³ між двома сусідніми кістками їдуть разом із ними й тільки підрізаються сусідами. Це економить час.
- `soft_skeleton()` (`src/soft_skeleton.cpp`): чого немає у скані кісток. Очні яблука, щитоподібний і перснеподібний хрящі, трахея, меніски, сесамоподібні кістки великого пальця стопи, слухові кісточки. Кожна записана коротким рівнянням і переведена в той самий B-сплайн, що й решта кісток.
- `Bone::deep`: така кістка лежить там, де її записано: її не підганяють під шкіру, і вона на шкіру не тисне.
- `cover`: товщина жиру над м'язом як частка загальної. На передпліччі, кисті, гомілці й обличчі шар тонкий, на стегнах і животі повний.
- `cord`: зв'язка. Вона має товщину з таблиці, не роздувається й не напружується.
- `in_hollow()`: м'язи в порожнині рота, горла й очниці. Шкіра там не стінка, тому `enclose()` їх не чіпає.
- Частини тіла впираються одна в одну: `fold()` і `contact()` зводять стегно з животом і литку зі стегном посередині. Кисті й стопи (`Skin::blunt`) самі не мнуться, під ними поступається плоть. Де кістка виштовхнула шкіру в іншу частину тіла, `enclose()` ще раз відсуває ту, що м'якша. Перевіряє `real_pose_tests`.
- `string()`: сухожилля біля зігнутого суглоба натягнуті, як тятива, і твердіші за шкіру, тож шкіра стоїть на них наметом. Коли суглоб прямий, крок нічого не робить. Сухожилля не сплющується від сусідів.

Порядок на кадр пише `dress()` у `src/living.cpp`, його й викликає `Living::frame()`:

```cpp
const auto poses = whole_body_poses(rig);                    // додає надколінки, лопатки й ключиці
joints.pose(poses, skin);                                    // шкіра за суглобами, згин іде дугою
solver.fold(link, skin, level);                              // складки: дві стінки сходяться, тканина виходить довкола
solver.solve(poses, level, genes, tension, {}, {.path = true});   // лише шлях м'язів між кістками
solver.string(link, skin, poses);                             // сухожилля біля зігнутого коліна й ліктя піднімають шкіру
const auto normals = skin_normals(skin, triangles);
solver.solve(poses, level, genes, tension, solids, {&link, skin});  // м'язи шукають місце всередині шкіри
solver.cover(link, skin, normals, genes);                    // жир і шкіра поверх м'язів
solver.tighten(link, skin, genes);                           // шкіра натягується й ковзає по фасції
solver.string(link, skin, poses);
inertia.step(solver, link, skin, dt, genes);                 // відставання й тряска
solver.contact(link, skin);                                  // складки й сидіння
solver.enclose(link, skin, &flow);                           // останнє слово: ніщо не виходить за шкіру
```

- **Кістка** тверда: шкіра над нею поступається.
- **Плече**: суглоб сам піднімає руку до межі, далі повертається й зсувається лопатка, ключиця йде вгору. Вбік вище прямого кута рука розвертається назовні, а при підйомі вперед розворот має межу, тож угорі обидва шляхи сходяться.
- **Стінка грудної клітки** (`rib_cage()`): міжреброві м'язи закривають щілини між ребрами. Жоден м'яз не провалюється всередину.
- **М'яз** тримає об'єм. Сухожилля не розтягуються, довжину міняє черевце: коротше стає товстішим і відпирає тіло назовні. Витиснуте в одному місці тече вздовж м'яза туди, де є простір.
- **Фасція** (спільна поверхня на рівній глибині) не пускає м'яз у м'яз, але дає їм ковзати один попри одного. `slides()` каже, хто на скільки з'їхав.
- **Фасція як програма** (`muscle_fascia.cpp`, числа в `Body::fascia`): пам'ятає, як м'язи лежали в спокої, і тягне їх назад, ніколи не вздовж м'яза. `taut` не дає м'язу зім'ятися, `sheet` тримає пучки одного листа поруч, `tie` не дає сусідам розійтися в згині.
- **Кріплення** (`muscle_root.cpp`): кожне волокно на кінці м'яза має своє місце на кістці, на широкому сухожилку або на сусідньому м'язі. Кінці шляхів стоять на поверхні кістки, а не поруч із нею.
- **Сухожилля як програма** (`sinew.cpp`): шість типів: сухожилок, спільний сухожилок (п'ятковий, триголового, чотириголового), апоневроз, зв'язка, кільце-утримувач (зап'ясток, долоня, гомілковостоп) і плівка між пучками одного м'яза. Програма знає, що з чим з'єднане, де лежить у позі й наскільки розтягнене. Вона нічого не малює: місця питає той, хто дивиться.
- **Вага і стійка** (`balance.cpp`): важить кожну частину тіла за об'ємом її кісток, м'язів і решти під шкірою. Природна стійка (`stand` у `asg/motion.js`) ставить стопи під таз і веде таз туди, де лінія ваги падає на 47 мм перед щиколотками, з живим похитуванням ([виміри на людях](https://www.frontiersin.org/articles/10.3389/fphys.2019.00625/pdf)).
- **Міст у DMC Rengine** (`bridge/`, вимикач `-DDMC_RENGINE_LIVING_BODY=ON` у кореневому CMake): `bake()` робить з живого тіла `modviz::CharacterPrototype`: точки, нормалі, трикутники, 58 вузлів і по три впливи на вершину з сумою 31. Це межі шкіри MOD, і декодер гри читає кожну вершину. Вузлів 58, а не 70, бо номер кістки там стоїть у байті помноженим на 4, тож хребет іде через ланку. Файлу MOD міст не пише.
- **Глибока фасція** (`envelope()`): натягнута плівка під жиром довкола всього тіла. Лежить на м'язах, перекидається через борозни між ними. Тонка всюди (0.4 мм), товста там, де каже `Body::sheets`: поперек, бік стегна, піхва прямого м'яза живота, підошва, долоня, зап'ястя, гомілковостоп. Де вона товща, там рельєф м'якший.
- **Широкі м'язи** - листи, а не шнури: `joins()` дає поверхню між сусідніми пучками одного м'яза (`Muscle::fan`).
- **Жорсткість**: м'яз гнеться одним довгим вигином. Те, що відсунуло його від власної лінії, розподіляється вздовж, тому сусіди не лишають на ньому хвиль.
- **Об'єм**: що м'яз втратив, коли сусіди його підрізали, перетікає у вільні щілини поруч.
- **В'язкість** (`Flow`): складка відкривається й закривається за соті частки секунди, а не стрибком, тому шкіра в русі не мерехтить. На початку кадру `flow.start(шкіра_за_суглобами, dt)`, після тряски `flow.ride(до, після)`.
- **Поверхневий шар** (`Muscle::outer`): найширший м'яз спини й трапеція лежать під самим жиром, глибокі - під ними.
- **Жир**: `Genes::fat` множить підшкірний шар, `Depot` каже, де він росте швидше. `fat_share()` - частка жиру в масі тіла, `fat_for()` - ген для потрібної частки. Зазор між м'язами росте разом із жиром.
- **Шкіра** - натягнута плівка: на згині тягне сусідню шкіру на себе. `skin_strain()` - розтяг у кожній точці.
- **Складка й опора** (`Solid`): тканина не зникає, а виходить довкола. Спокійні місця (`Calm`) завжди гладкі.
- **Напруга**: 0 - м'яз м'який і ховається під жиром, .5 - звичайний стан, 1 - твердий, рельєф видно.
- **Тряска** (`Inertia`): кожна точка - затухаючий маятник із частотою хвилі зсуву в шарах під нею.
- `enclose()` питає замкнену шкіру, скільки разів вона обходить точку, тож сітка має бути без дірок.

Справжні пози перевіряє `tests/real_pose_tests.cpp`: кішка з вигнутою спиною, кішка, що тягнеться, планка, підтягування, випад і крок у випад кадр за кадром. Кути суглобів записані в `tests/real_poses.hpp`, ваги шкіри - у `body/ada.weights` (4 суглоби й 4 частки на точку, по байту).
- Обмеження: у глибокому присіданні стегнова кістка ще торкається шкіри в складці паху (до 3 мм), а в складках лишаються поодинокі дрібні перетини шкіри. Обличчя, пальці й стопи йдуть лише за суглобами: м'язи там є, але шкіру не рухають.

### Одяг: шорти й легінси

`include/rengine/lsg/garment.hpp`. Одяг - окремий шар тканини поверх будь-якої шкіри. Тіло про нього не знає, тому його можна вдягти, зняти чи замінити будь-коли.

```cpp
auto shorts = Garment::legwear(rest_skin, triangles, shorts_cut());   // або leggings_cut()
shorts.step(skin, dt);                                                // щокадру, після шкіри
shorts.tuck(skin_to_draw);                                            // лише для малювання
```

- Викрійка вирізається зі шкіри в стані спокою двома площинами й натягується над западинами тіла. `LegCut` задає пояс, довжину, запас, розкльош, тугість і тканину: вагу, розтяг, згин, тертя, товщину.
- Тканина рухається сама: вага, розтяг, згин, тертя, пояс на гумці, відставання під час руху. Крок усередині 1/600 с.
- `hidden()` каже, які трикутники шкіри закриті й не потребують малювання. `reset()` вдягає наново.
- `Garment::suit()` викроює одяг уздовж будь-якого заданого краю, наприклад суцільний костюм: для кожної точки шкіри дається, на скільки мм вона всередині краю, і за бажанням форма, за якою кроїти. `drawn()` каже, наскільки розтягнуті нитки, `away()` - на скільки мм тканина відходить від тіла.
- Обмеження: складки тканини ще не стикаються одна з одною, штанина не стикається з іншою ногою.

## Device geometry/projection diagnostic protocol

The fourth HUD button cycles:

1. `GENOME_PERSPECTIVE` — continuous genome deformation + perspective camera.
2. `RAW_PERSPECTIVE` — undeformed RMS0 + the same perspective camera.
3. `RAW_ORTHOGRAPHIC` — undeformed RMS0 + diagnostic orthographic projection.

Use this order when validating a physical Android device. If RAW orthographic is correct but RAW perspective is not, investigate camera/projection/orientation. If both RAW modes are correct but Genome perspective is not, investigate the continuous anatomy path. If RAW orthographic is already incorrect, investigate RMS0/index/import/render topology before material or genome work.

Android diagnostics are emitted under Logcat tag `RengineLSG`; Windows diagnostics are printed to stdout. A physical-device visual PASS still requires a real run and cannot be inferred from CI alone.

## Build host tests

```sh
cmake -S labs/lsg -B build-lsg -G Ninja -DRENGINE_LSG_BUILD_VIEWER=OFF
cmake --build build-lsg
ctest --test-dir build-lsg --output-on-failure
```

Compile a development profile explicitly with:

```sh
build-lsg/lsg_compile labs/lsg/assets/profiles/character_0.lsg.json build-lsg/character_0.lsg
```

Audit an RMS0 deformation contract with:

```sh
build-lsg/lsg_mesh_audit human_base.rmesh
```

## Android build

Current stable build baseline (September 2026): AGP 9.4.0, Gradle 9.6, compile/target SDK 36, NDK r30 `30.0.16248370`, CMake 3.22.1. API 37 is not claimed as the runtime baseline while Android 17 remains a preview platform.

```sh
gradle -p labs/lsg/viewer/android :app:assembleDebug
```

Output: `labs/lsg/viewer/android/app/build/outputs/apk/debug/app-debug.apk`.

## Evidence policy

Do not mark hyperrealism, GPU-memory budget, shimmer stability or final device acceptance PASS until measured on a real build/device. Automated C++/shader/APK build evidence is necessary but does not replace physical-device visual and performance evidence. FPS/CPU telemetry is diagnostic only until measured on the target device; current v0 does not yet expose true Vulkan GPU timestamp timing.
