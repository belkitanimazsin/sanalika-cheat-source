<div align="center">

# SanalikaESP (Windows XP Edition)

**External C++20 Direct3D 11 + Dear ImGui ESP &amp; LocalPlayer Speed Utility for Sanalika (Adobe AIR)**

<p>
  <img src="https://img.shields.io/badge/Language-C%2B%2B20-00599C?style=for-the-badge&logo=cplusplus" alt="C++20" />
  <img src="https://img.shields.io/badge/Platform-Windows%20x64-0078D6?style=for-the-badge&logo=windows" alt="Windows x64" />
  <img src="https://img.shields.io/badge/Renderer-Direct3D%2011%20%2B%20ImGui-21A121?style=for-the-badge" alt="D3D11 + ImGui" />
  <img src="https://img.shields.io/badge/Target-Sanalika%201.0.206%20(AIR%2051.4.1.2)-FF9900?style=for-the-badge" alt="Target" />
</p>

<p>
  <img src="https://cdn.discordapp.com/attachments/1583549694343127132/1583559001335922850/image.png?ex=6b26d3bf&amp;is=6b25823f&amp;hm=0f66571f9aa1026f4776ce1988ad048877d62a4f91eead4084724f7113086870&amp;" alt="SanalikaESP Preview" width="820" />
</p>

</div>

---

<h2>Overview</h2>
<p>
  <strong>SanalikaESP</strong> is an external x64 Windows overlay tool that reads the live 32-bit (WOW64) <code>Adobe AIR.dll</code> display tree (<code>StageObject</code> &rarr; <code>SObject</code>) in <code>Sanalika.exe</code>, extracts active player coordinates and Unicode names, and renders an interactive <strong>Windows XP Luna Blue</strong> Dear ImGui interface over the game client.
</p>

<h2>Features</h2>
<table>
  <thead>
    <tr>
      <th>Feature</th>
      <th>Description</th>
    </tr>
  </thead>
  <tbody>
    <tr>
      <td><strong>Player ESP</strong></td>
      <td>2D bounding boxes, foot markers, and bottom-center snaplines for all players on Stage.</td>
    </tr>
    <tr>
      <td><strong>Unicode Nicknames</strong></td>
      <td>Reads UTF-16LE and 8-bit <code>avmplus::String</code> player names directly from <code>§衊§</code> <code>SpriteObject</code> instances.</td>
    </tr>
    <tr>
      <td><strong>Auto LocalPlayer</strong></td>
      <td>Automatically identifies your own character via the unique <code>isMe</code> flag (<code>+0x11C == 1</code>) and highlights it in cyan.</td>
    </tr>
    <tr>
      <td><strong>Speed Multiplier</strong></td>
      <td>Modifies <code>LocalPlayer + 0x1C8</code> (<code>double</code>, <code>1.0x</code>&ndash;<code>5.0x</code>) and automatically restores <code>1.0</code> on disable or exit.</td>
    </tr>
    <tr>
      <td><strong>Windows XP ImGui UI</strong></td>
      <td>Transparent D3D11 + DWM overlay with click-through toggling and Tahoma Turkish/Cyrillic/Latin-Extended font support.</td>
    </tr>
  </tbody>
</table>

<h2>Hotkeys</h2>
<table>
  <thead>
    <tr>
      <th>Key</th>
      <th>Action</th>
    </tr>
  </thead>
  <tbody>
    <tr>
      <td><kbd>INSERT</kbd></td>
      <td>Toggle Windows XP ImGui menu (switches overlay between interactive &amp; click-through)</td>
    </tr>
    <tr>
      <td><kbd>F7</kbd></td>
      <td>Toggle ESP rendering</td>
    </tr>
    <tr>
      <td><kbd>F8</kbd></td>
      <td>Toggle snaplines</td>
    </tr>
    <tr>
      <td><kbd>END</kbd></td>
      <td>Restore speed to <code>1.0x</code> and exit cleanly</td>
    </tr>
  </tbody>
</table>

<h2>Project Structure</h2>
<pre><code>sanalika/
├── CMakeLists.txt
├── README.md
├── src/
│   ├── main.cpp              # Attach loop, hotkeys, LocalPlayer speed writer
│   ├── offsets.hpp           # Verified Adobe AIR 51.4.1.2 &amp; Sanalika 1.0.206 offsets
│   ├── process_reader.hpp/cpp# WOW64 module lookup &amp; safe Read/WriteProcessMemory wrapper
│   ├── stage_scanner.hpp/cpp # StageObject finder &amp; SObject display-tree walker
│   └── overlay.hpp/cpp       # D3D11 transparent swapchain &amp; Windows XP ImGui UI
└── third_party/
    └── imgui/                # Dear ImGui v1.91.8 (Win32 + DX11 backends)
</code></pre>

<h2>Build Instructions (MSVC x64)</h2>
<p>Requires <strong>Visual Studio (MSVC C++20)</strong>, <strong>Windows SDK</strong>, and <strong>CMake &ge; 3.20</strong>.</p>
<pre><code>"D:\Visual studio\VC\Auxiliary\Build\vcvars64.bat"
cmake -S . -B build -A x64
cmake --build build --config Release
</code></pre>
<p>The compiled binary is generated at <code>build\Release\SanalikaESP.exe</code>.</p>

<h2>Verified Target Offsets</h2>
<details>
  <summary><strong>Sanalika 1.0.206 / Adobe AIR.dll 51.4.1.2 (Size: <code>0x00FCF000</code>)</strong></summary>
  <br />
  <table>
    <thead>
      <tr>
        <th>Symbol / Field</th>
        <th>Offset / RVA</th>
        <th>Notes</th>
      </tr>
    </thead>
    <tbody>
      <tr>
        <td><code>StageObject</code> vftable</td>
        <td><code>AIR + 0x00C4A850</code></td>
        <td>RTTI-verified vftable RVA</td>
      </tr>
      <tr>
        <td><code>SObject</code> vftable</td>
        <td><code>AIR + 0x00C33FFC</code></td>
        <td>Flash native DisplayList node</td>
      </tr>
      <tr>
        <td><code>SObject::parent / next / firstChild</code></td>
        <td><code>+0x0C / +0x10 / +0x14</code></td>
        <td>Display tree pointers</td>
      </tr>
      <tr>
        <td><code>SObject::matrix (a, d, tx, ty)</code></td>
        <td><code>+0x2C, +0x38 / +0x3C, +0x40</code></td>
        <td><code>float</code> scale, <code>int32</code> twips (<code>1/20 px</code>)</td>
      </tr>
      <tr>
        <td><code>SObject::scriptObject</code></td>
        <td><code>+0x9C</code></td>
        <td>AS3 <code>ScriptObject*</code></td>
      </tr>
      <tr>
        <td><code>Player (&#167;&#34890;&#167;)::isMe</code></td>
        <td><code>+0x011C</code></td>
        <td><code>uint32_t</code> (<code>1</code> for LocalPlayer)</td>
      </tr>
      <tr>
        <td><code>Player (&#167;&#34890;&#167;)::name</code></td>
        <td><code>+0x0130</code></td>
        <td>Tagged <code>avmplus::String*</code></td>
      </tr>
      <tr>
        <td><code>Player (&#167;&#34890;&#167;)::speed</code></td>
        <td><code>+0x01C8</code></td>
        <td><code>double</code> (default <code>1.0</code>)</td>
      </tr>
    </tbody>
  </table>
</details>
