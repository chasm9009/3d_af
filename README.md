# Project_Cthulhu

Developed with Unreal Engine 5


## Overview of the Game
This is not really a game but an exploration of different game mechanics and systems that I later want to turn into a game.

The game would be a horror non-liminal game. Where the objective is to get loot and avoid any danger.
While the game potentially shifts the entire room the player is in to a different floor or location. 

There are 3 systems that where explored.
* A homemade player controller with custom animation controls. (c++ and blueprint for the animation blending)
* A simple door that has physics constraints and open with the press of a button. (blueprint)
* A portal manager and portal actors (c++ and a material)

Besides that I created some basic models, to model an office (i did not get so far). 
The model are a little weird but the purpose is to allow for while the game is running changing the location of the room without changing the exterior.

## Running It

1. Download unreal version 5.8.3
2. Clone the repository
3. Setup git lfs. (git lfs install, git lfs pull)
4. The prototype requires a computer with mouse and keyboard.

(There is no real game, it should open on the default scene, just press the green play button i)

* e to interact
* wasd to move
* mouse to look
## Project Parts 
### Scripts
* PlayerCharater
* DevGameMode
* Portal_manager
* Portal_actor
### Blueprints
* Interactive_door
* 1x1_ceiling_light
* 1x2_ceiling_light
### Models
* TOO MANY TO MENTION (just look in the /Game/Geometry/Meshes/office_tileset) folder.

## Timetable
The time used is not accurate at all, just a wary rough estimation

| Task                                          | Time it Took (in hours) |
|-----------------------------------------------|-------------------------|
| Setting up Unreal, making a project in GitHub | 0.5                     |
| Research                                      | 4                       |
| Creating 3D models                            | 3                       |
| Player movement + animation blending          | 5                       |
| Portal Actor and manager.                     | 15                      |
| Bugfixing                                     | 5                       |
| Code documentation                            | 1                       |
| Making readme                                 | 1                       |
| all                                           | 34.5                    |

## Short video
TODO: insert Youtube link
## References / inspiration
An excellent video on portal mechanics in video games:
https://www.youtube.com/watch?v=cWpFZbjtSQg&t=14s

