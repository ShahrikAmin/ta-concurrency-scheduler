Project Description:

Creating a concurrent application that allows Teaching Assistants (TAs) to grade tests in a coordinated and methodical way is the task at hand. The application manages TAs' access to a common student database and makes sure that no more than two TAs mark at once. Three components make up the solution, which gradually adds shared memory and semaphores to control concurrency.

Part 2a: 
Fundamental Concurrent Resolution
This section's objective is to create a simple C/C++ program that mimics the actions of five TAs who are marking tests at the same time. Concurrency concerns are not taken into account at this time.


Compilation:
gcc -o ta_marking_a Part2_A_101276841_101155583.c -lrt
./ta_marking_a

Section 2b: Shared Memory-Based Semaphore-Based Solution
By adding shared memory and semaphores for synchronisation and inter-process communication, this section improves on the earlier solution.
Compilation:
gcc -o ta_marking_b Part2_B_101276841_101155583.c -lrt
./ta_marking_b

Part 2c: Enhanced Semaphore Protocol
The final part enhances the semaphore mechanism to prevent potential issues such as deadlock or livelock while maintaining synchronization between the processes.
Compilation:
gcc -o ta_marking_c Part2_C_101276841_101155583.c -lrt
./ta_marking_c
