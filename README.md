##### Math Behind the Mountain: Procedural Terrain Generation

###### Brody Silva

###### HRUMC 2026



This project was created to be demonstrated live at the 2026 Hudson River Undergraduate Math Conference.



###### **Requirements**

CMake 3.20+

Visual Studio, or similar build tools

Git



###### **Controls**

Left-click drag to orbit the camera

Scroll wheel to zoom in and out

Expand ImGui panel to switch terrain mode, adjust values, and regenerate seed



###### **Code Structure**

main.cpp renders the scene, handles all OpenGL code, and handles the ImGui panel

noise.h contains all math helper functions to generate terrain based on current settings

terrain.vs handles generating vertex data to be drawn to the scene

terrain.fs handles generating color and lighting for the scene

