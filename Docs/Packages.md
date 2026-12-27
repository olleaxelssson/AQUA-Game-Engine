# Packages between projects

A package takes parts of one project to another one: prefabs, levels, models, pictures, sounds, effects and scripts. It is one file, `.aqua-pack`. It has all that its parts need.

## Make one

1. Open the project that has the parts. Select **Tools → Packages**, then **Make one**.
2. Tick the files and scripts. For an object of the scene, select it and press **Add the selected object**: it becomes a prefab. What the files need goes along by itself. Hold the mouse over the line below the list to see all of it.
3. Give it a name and a version.
4. **Put it on the shelf** keeps it for all your projects. **Save as a file...** writes a file for somebody else.

A file outside the project cannot go in. Bring it into the project first.

## Take one

1. Open the project that gets it. Select **Shelf** and click the package. For a file, drop it on AQUA, or press **Bring a file...**.
2. Read the list. **New** is not in the project. **You have another one** has the same name but other contents: it stays, unless you tick **Replace**.
3. If it has scripts, click them to read them. A script is a program: when AQUA builds it, it can do all that you can do on this computer. Tick **I trust who made it** only when you do.
4. Press **Add to the project**.

The files go to the same folders as in the first project. Scripts go to `GameScripts`, which all your projects share. When something goes wrong, the project stays as it was.

## Bring it to a new version

1. In the first project, change the parts. In **Shelf**, press **+** beside the package. Then put it on the shelf again.
2. In the other project, **In this project** says that the shelf has a newer one. Click it and press **Update**.

Files that you changed by hand stay as they are. Tick **Replace** to take those of the package. A file that you moved in AQUA gets its update at the new place.

## Take it out

In **In this project**, press the trash button. The files go to the Recycle Bin. These stay: files that you changed, files that were there before, and files that another package also has.

## What is refused

A damaged file, a file with a place outside the project, a program that is not a script, and a level or prefab that uses files outside the package. The sum in a package finds damage. It does not prove who made it.

The project keeps its list in `Packages/<name>.package`. Keep these files with the project.
