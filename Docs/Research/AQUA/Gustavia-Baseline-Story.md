# "Gustavia" (working title): A Baseline Story for Swedish Saint-Barthélemy

This story applies the findings of Research Report 11: one central relationship, story told during play, interrupt and resume dialogue, a blended camera, companion traversal, and a pacing curve. It is also shaped to fit AQUA's first milestone (walk, climb, cover, a second area streaming in).

---

## 1. Historical frame: fact versus fiction
**Verified facts (sources at the end):**
- France gave Saint-Barthélemy to Sweden in **1784**. On **7 September 1785** the new governor, **Salomon von Rajalin** (governor 1785–87), made the island a **free port**. The harbour, then called **Le Carénage**, was renamed **Gustavia** after King **Gustav III**.
- Slavery remained legal on the island from 1784 until the Swedish state granted the last legally owned enslaved people their freedom in **October 1847**. Hans Högman gives the date as **9 October 1847**.
- A devastating **hurricane in 1850** was followed by a **fire in 1852** (Wikipedia, citing these dates). Some tourism sites date the hurricane to 1852 instead. If the game uses it, check the date in a primary source.
- Sweden held a referendum in **1877**. The island went back to **France in 1878** under Oscar II, the last Swedish king to rule it.

**Fiction:** every character below and the main plot are invented. Real governors and landmarks, such as the Swedish forts overlooking the harbour and the stone warehouses of Gustavia, can appear in the background. Check the names and layout of the forts against Swedish archives before modelling them; Riksarkivet and the Saint-Barth museum (Wall House) are good starting points.

**Chosen period:** **June to October 1847**, the final months before emancipation. This gives the game a countdown that history fixes in place, and a moral core: people will be free on a known date, and some owners will try to prevent it. The core conflict (smuggling enslaved people off the island before that date) is invented but plausible, because slavery was still legal nearby, for example in the Danish West Indies until 1848.

> **Care note:** the story makes enslaved and free Black islanders **people with agency**, not props. Before writing the final script, hire a sensitivity and historical consultant, ideally with Caribbean and Saint-Barth heritage. Avoid scenes that use suffering only for shock.

---

## 2. The central relationship (report 11, point 1)
**Elias Sandberg (player):** a Swedish former naval gunner, 38, stranded in Gustavia after his ship left without him. He drinks, does small smuggling jobs through the free port, and owes money to the wrong merchant. He is cynical and funny, and hides his guilt: years ago he served on a ship that carried enslaved people, and he did nothing.

**Marie-Rose Questel (companion):** 24, a free woman of colour, boat pilot and net-mender from the **Corossol** side of the island. She has spent ten years saving to buy her younger brother **Joachim** out of slavery. She is sharp and stubborn, the best climber and sailor on the island, and has no patience for Elias's self-pity.

**The arc:** at first she uses him, and he uses her. By the end he chooses to act when it costs him something, and she chooses to trust a Swede. **Neither rescues the other; they rescue Joachim together.** She is not a sidekick: in several scenes she leads and the player follows.

**Antagonist: Herr Carl-Magnus Ridderstolpe**, a merchant with a warehouse on the harbour. He plans to ship the enslaved people he owns, including Joachim, out to a colony where slavery is still legal before emancipation day, and to keep the compensation money anyway through false papers. He is polite, reasonable, and believes he is protecting the colony's economy. **A villain who thinks he is sensible is scarier than a cartoon one.**

**The grey middle: Governor's clerk Anders Lindh.** He knows about the false papers. He could stop them, but he fears for his post. He gives the player a late choice: expose him, or use him.

---

## 3. Structure and pacing curve (report 11, point 8)
Five acts. The quiet-to-loud pattern shows where each peak is followed by a valley.

| Act | Title | Intensity | Core beats | Milestone features used |
|---|---|---|---|---|
| 1 | **The Free Port** | low → medium | Elias is in debt. He does a smuggling job for Ridderstolpe at night: climbing warehouse roofs, hiding behind crates from the Swedish watch. He sees Joachim in chains in the cellar. Marie-Rose catches Elias stealing her boat. | walk, climb, cover, first streaming (harbour to hillside) |
| 2 | **Corossol** | valley | Quiet day in Marie-Rose's village. Mending nets, optional conversations, learning to sail. She tells him about the money she has saved. He lies about the cellar. | walk-and-talk, optional prompts |
| 3 | **The Papers** | rising | Break into the governor's archive and find the false shipping papers. The clerk Lindh catches them. Chase over the rooftops of Gustavia. **Midpoint reveal:** Elias confesses what he saw. Marie-Rose leaves him. | climbing chase, interrupt and resume dialogue |
| 4 | **Storm Season** | valley → peak | Elias works alone, badly. A hurricane warning arrives: the ship sails early. Marie-Rose comes back (her choice, not his). A quiet night before the raid, watching the storm roll in from the fort. | companion help-up climbs, shared cover |
| 5 | **Ninth of October** | peak → soft landing | Storm-night raid on the warehouse and ship. Elias has to hold cover under fire while Marie-Rose frees the prisoners; the player protects her. The ship is lost in the storm. **Epilogue:** emancipation day in Gustavia. Joachim is free, with no speeches, just a walk through town with the three of them. End on the bells. | cover combat, weather, crowd scene |

---

## 4. Scenes that carry the emotion (report 11, points 3–7)
1. **"The Cellar Window" (Act 1).** The player climbs a warehouse, peeks through a grate, and sees Joachim. **No cutscene:** the camera just slows and narrows (field of view 40 → 30), the music drops out, and Joachim looks up at the player. Control stays with the player. Elias says one line under his breath.
2. **"Net Mending" (Act 2).** The player holds a button to keep the net taut while Marie-Rose talks. If the player lets go, she pauses: "Are you listening, Swede?" The mechanic *is* the intimacy (God of War-style action as relationship).
3. **"Rooftop Chase" (Act 3).** Walk-and-talk under pressure. Arguments **interrupt** when the watch appear, and **resume** when safe: "…and another thing—".
4. **"The Confession" (Act 3).** A single blended shot from gameplay into a close two-shot on the steps of a church. Pull focus with shallow depth of field. She turns away, and the camera blends back to gameplay with the player alone.
5. **"Help Up" (Acts 4–5).** Marie-Rose reaches down to pull Elias up a ledge. In Act 1 she refused to; in Act 4 she offers without a word. The **same animation means something new**.
6. **"Bells" (Epilogue).** A free walk through Gustavia with NPCs celebrating. Joachim walks between them. No objectives, just optional barks from islanders. It ends when the player reaches the harbour.

### Music and sound direction
- Solo fiddle and hand drums for island life. Low Swedish hymn motifs tied to the colonial power.
- Stems layered by alert state (`Senses`).
- Complete silence in scenes 1 and 4.

---

## 5. Mapping to AQUA features
| Story need | AQUA system | Work needed |
|---|---|---|
| Cutscenes with blended cameras | `Sequence` (`sequence.hpp`) | Add `blend` keyword for the first and last shot |
| Dialogue, choices (Lindh) | `Story`/`Teller` (`story.cpp`) | Play over gameplay, interrupt and resume |
| Swedish, French, English text | `WordTable` CSV | Translate the script |
| Faces, lip sync | glTF morph targets | Eyes, blinks, visemes (report 11, step 3–4) |
| Climb, cover, chase | traversal prototype (report 4) | Companion help-up / shared cover |
| Harbour → Corossol streaming | `Regions` (report 3, S1–S9) | The first milestone's "second area" |
| Night watch patrols | `Brain`, `Senses`, `WalkMap` (report 8) | Patrol routes |
| Hurricane night | weather and lighting work (reports 5, 7) | Rain, wind and lightning; later |

### Vertical slice = first milestone
**Act 1, the night job.** One warehouse block of Gustavia. Walk, climb a roof, hide in cover from two watchmen, and see the cellar window (scene 1). Then follow Marie-Rose's boat as the **Corossol shoreline streams in**. This one slice tests every milestone system and the core emotional hook.

---

## 6. Honest scope warnings
- The **epilogue crowd** and the **hurricane** are the most expensive parts. Cut them to a smaller scale if needed; the story still works.
- Voice acting: three main roles (Elias, Marie-Rose, Ridderstolpe) plus barks. Cast Marie-Rose and Joachim with actors of matching heritage, and get help with the island's French creole (Patois) and Swedish accents.
- The recreation of 1847 Gustavia needs research: building plans, fort positions and harbour depth. The Swedish National Archives (Riksarkivet) hold colonial records. Start by checking old maps before modelling.

## Sources
- https://en.wikipedia.org/wiki/Swedish_colony_of_Saint_Barth%C3%A9lemy (kings, governors, abolition)
- https://en.wikipedia.org/wiki/Saint_Barth%C3%A9lemy (1847 freedom, 1850 hurricane, 1852 fire)
- http://www.hhogman.se/saint-barthelemy_eng.htm (Rajalin, 9 October 1847)
- https://en.wikipedia.org/wiki/Swedish_slave_trade
- https://stbarthdaycharter.com/swedish-gustavia-st-barts-history/ (1852 fire, 1877 referendum)
