#ifdef __APPLE__
#include <GLUT/glut.h>
#else
#include <GL/glut.h>
#endif

#include <iostream>
#include <vector>
#include <string>
#include <cmath>
#include <ctime>
#include <cstdlib>

// Window Dimensions
const int WIN_W = 1600;
const int WIN_H = 900;

enum NodeType { ROUTER, L3_SWITCH, L2_SWITCH, AP, PC, PRINTER, LAPTOP, PHONE, SERVER };
enum LinkType { ETH_STRAIGHT, ETH_CROSS, SERIAL_WAN, WIRELESS, VPN_TUNNEL };

struct Node {
    int id;
    std::string name;
    std::string subtext;
    float x, y;
    NodeType type;
};

struct Link {
    int u, v;
    LinkType type;
};

struct Packet {
    std::vector<int> path;
    int currentHop;
    float progress; // 0.0f to 1.0f along current link
    float speed;
    float r, g, b;
    std::string label;
    bool active;
};

std::vector<Node> nodes;
std::vector<Link> links;
std::vector<Packet> packets;
bool autoTraffic = true;

// Helper to draw text on screen
void drawText(float x, float y, const std::string& text, void* font = GLUT_BITMAP_HELVETICA_10, float r = 0.1f, float g = 0.1f, float b = 0.1f) {
    glColor3f(r, g, b);
    glRasterPos2f(x, y);
    for (char c : text) {
        glutBitmapCharacter(font, c);
    }
}

// Helper to draw a filled rectangle with border
void drawBox(float x, float y, float w, float h, float r, float g, float b, float alpha = 1.0f, bool dashedBorder = false) {
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(r, g, b, alpha);
    glBegin(GL_QUADS);
    glVertex2f(x, y);
    glVertex2f(x + w, y);
    glVertex2f(x + w, y + h);
    glVertex2f(x, y + h);
    glEnd();

    if (dashedBorder) {
        glEnable(GL_LINE_STIPPLE);
        glLineStipple(2, 0xAAAA);
    }
    glColor3f(0.2f, 0.2f, 0.2f);
    glLineWidth(1.2f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(x, y);
    glVertex2f(x + w, y);
    glVertex2f(x + w, y + h);
    glVertex2f(x, y + h);
    glEnd();
    if (dashedBorder) glDisable(GL_LINE_STIPPLE);
}

// Helper to draw an oval/ellipse for OSPF & Cloud zones
void drawEllipse(float cx, float cy, float rx, float ry, float r, float g, float b, float alpha) {
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(r, g, b, alpha);
    glBegin(GL_POLYGON);
    for (int i = 0; i < 60; i++) {
        float theta = 2.0f * 3.1415926f * float(i) / 60.0f;
        glVertex2f(cx + rx * cosf(theta), cy + ry * sinf(theta));
    }
    glEnd();

    glColor4f(0.5f, 0.5f, 0.5f, 0.7f);
    glLineWidth(1.0f);
    glBegin(GL_LINE_LOOP);
    for (int i = 0; i < 60; i++) {
        float theta = 2.0f * 3.1415926f * float(i) / 60.0f;
        glVertex2f(cx + rx * cosf(theta), cy + ry * sinf(theta));
    }
    glEnd();
}

void addNode(int id, std::string name, float x, float y, NodeType type, std::string sub = "") {
    nodes.push_back({id, name, sub, x, y, type});
}

void addLink(int u, int v, LinkType type) {
    links.push_back({u, v, type});
}

// Spawn a packet along a node path
void spawnPacket(std::vector<int> path, std::string label, float r, float g, float b, float speed = 0.022f) {
    if (path.size() < 2) return;
    packets.push_back({path, 0, 0.0f, speed, r, g, b, label, true});
}

// Trigger the exact Scenario 0 shown in the screenshot (PC 1 -> Laptop7 ICMP)
void triggerICMPScenario() {
    // Path: PC1 (22) -> SW1 (10) -> Office-ML1 (4) -> HQ-Router (0) -> ISP1 (2) -> BR-Router (1) -> Admin-ML1 (6) -> SW7 (16) -> AP7 (20) -> Laptop7 (48)
    spawnPacket({22, 10, 4, 0, 2, 1, 6, 16, 20, 48}, "ICMP Echo Req (PC1->Laptop7)", 0.1f, 0.85f, 0.2f, 0.018f);
}

void triggerVPNScenario() {
    // Path across IPSec Tunnel directly between HQ-Router (0) and BR-Router (1)
    spawnPacket({25, 11, 5, 0, 1, 7, 15, 37}, "ESP/IPSec Data", 1.0f, 0.55f, 0.0f, 0.020f);
}

void triggerServerScenario() {
    // PC 6 (37) -> SW6 (15) -> Admin-ML1 (6) -> BR-Router (1) -> ISP2 (3) -> HQ-Router (0) -> SSS-SW (8) -> Web Server (56)
    spawnPacket({37, 15, 6, 1, 3, 0, 8, 56}, "HTTP GET", 0.1f, 0.5f, 1.0f, 0.022f);
}

void initTopology() {
    // Core Routers & ISPs (0 - 3)
    addNode(0, "2911 HQ-Router", 495, 455, ROUTER, "192.168.102.88/30");
    addNode(1, "2911 BR-Router", 735, 455, ROUTER, "PAT+ACL1");
    addNode(2, "2811 ISP1", 560, 625, ROUTER, "MAIN ISP");
    addNode(3, "2811 ISP2", 665, 625, ROUTER, "BACKUP ISP");

    // Multilayer Distribution Switches (4 - 7)
    addNode(4, "3650-24PS", 390, 585, L3_SWITCH, "Office-Multilayer");
    addNode(5, "3650-24PS", 380, 325, L3_SWITCH, "Office-Multilayer2");
    addNode(6, "3650-24PS", 865, 585, L3_SWITCH, "Admin-Multilayer");
    addNode(7, "3650-24PS", 865, 325, L3_SWITCH, "Admin-Multilayer2");

    // Server Switch (8)
    addNode(8, "2960-24TT", 605, 325, L2_SWITCH, "SSS-SW");

    // Office Building L2 Switches (10 - 13) & Access Points (18 - 21)
    float offY[4] = {650, 510, 380, 240};
    for (int i = 0; i < 4; i++) {
        addNode(10 + i, "2960-24TT SW" + std::to_string(i + 1), 260, offY[i], L2_SWITCH);
        addNode(14 + i, "Access Point AP" + std::to_string(i + 1), 145, offY[i] + 25, AP);
        addNode(22 + i * 4, "PC " + std::to_string(i + 1), 185, offY[i] + 55, PC, (i == 0 ? "192.168.100.6" : ""));
        addNode(23 + i * 4, "Printer " + std::to_string(i + 1), 185, offY[i] - 15, PRINTER);
        addNode(24 + i * 4, "Laptop " + std::to_string(i + 1), 75, offY[i] + 55, LAPTOP);
        addNode(25 + i * 4, "SMT" + std::to_string(i + 1), 75, offY[i] - 5, PHONE);
    }

    // Administration Building L2 Switches (14 - 17 -> IDs 38..53)
    float admY[4] = {650, 510, 370, 230};
    for (int i = 0; i < 4; i++) {
        int swId = 38 + i * 4;
        addNode(swId, "2960-24TT SW" + std::to_string(i + 5), 1015, admY[i], L2_SWITCH);
        addNode(swId + 1, "PC " + std::to_string(i + 5), 1120, admY[i] + 55, PC);
        addNode(swId + 2, "Printer " + std::to_string(i + 5), 1120, admY[i] - 10, PRINTER);
        addNode(swId + 3, "Access Point AP" + std::to_string(i + 5), 1190, admY[i] + 25, AP);
        addNode(54 + i * 2, "Laptop" + std::to_string(i + 5), 1275, admY[i] + 55, LAPTOP, (i == 2 ? "192.168.101.199" : ""));
        addNode(55 + i * 2, "SMT" + std::to_string(i + 5), 1275, admY[i] - 5, PHONE);
    }

    // Server-Side Network Nodes (62 - 65)
    addNode(62, "DHCP Server", 550, 285, SERVER);
    addNode(63, "DNS Server", 580, 230, SERVER);
    addNode(64, "Email Server", 630, 230, SERVER);
    addNode(65, "Web Server", 660, 285, SERVER);

    // --- LINKS ---
    // WAN Serial Links (Red)
    addLink(0, 2, SERIAL_WAN);
    addLink(0, 3, SERIAL_WAN);
    addLink(1, 2, SERIAL_WAN);
    addLink(1, 3, SERIAL_WAN);
    // Direct Router Link & VPN Tunnel
    addLink(0, 1, ETH_CROSS);
    addLink(0, 1, VPN_TUNNEL);

    // HQ Router to Office L3 Switches & Server Switch
    addLink(0, 4, ETH_STRAIGHT);
    addLink(0, 5, ETH_STRAIGHT);
    addLink(0, 8, ETH_STRAIGHT);

    // BR Router to Admin L3 Switches
    addLink(1, 6, ETH_STRAIGHT);
    addLink(1, 7, ETH_STRAIGHT);

    // Office L3 to L2 Switches (Redundant Crossovers)
    for (int i = 0; i < 4; i++) {
        addLink(4, 10 + i, ETH_CROSS);
        addLink(5, 10 + i, ETH_CROSS);
        // End devices
        addLink(10 + i, 14 + i, ETH_STRAIGHT);
        addLink(10 + i, 22 + i * 4, ETH_STRAIGHT);
        addLink(10 + i, 23 + i * 4, ETH_STRAIGHT);
        addLink(14 + i, 24 + i * 4, WIRELESS);
        addLink(14 + i, 25 + i * 4, WIRELESS);
    }

    // Admin L3 to L2 Switches (Redundant Crossovers)
    for (int i = 0; i < 4; i++) {
        int swId = 38 + i * 4;
        addLink(6, swId, ETH_CROSS);
        addLink(7, swId, ETH_CROSS);
        addLink(swId, swId + 1, ETH_STRAIGHT);
        addLink(swId, swId + 2, ETH_STRAIGHT);
        addLink(swId, swId + 3, ETH_STRAIGHT);
        addLink(swId + 3, 54 + i * 2, WIRELESS);
        addLink(swId + 3, 55 + i * 2, WIRELESS);
    }

    // Server Links
    for (int s = 62; s <= 65; s++) addLink(8, s, ETH_STRAIGHT);
}

// Find node index in vector by ID
int findNodeIdx(int id) {
    for (size_t i = 0; i < nodes.size(); i++) {
        if (nodes[i].id == id) return i;
    }
    return 0;
}

void drawNodeIcon(const Node& n) {
    float x = n.x, y = n.y;
    switch (n.type) {
        case ROUTER:
            drawEllipse(x, y, 20, 14, 0.25f, 0.65f, 0.75f, 1.0f);
            glColor3f(1, 1, 1);
            glBegin(GL_LINES);
            glVertex2f(x - 10, y); glVertex2f(x + 10, y);
            glVertex2f(x, y - 7);  glVertex2f(x, y + 7);
            glEnd();
            break;
        case L3_SWITCH:
            drawBox(x - 18, y - 14, 36, 28, 0.2f, 0.6f, 0.75f);
            glColor3f(1, 1, 1);
            glBegin(GL_LINES);
            glVertex2f(x - 12, y - 8); glVertex2f(x + 12, y + 8);
            glVertex2f(x - 12, y + 8); glVertex2f(x + 12, y - 8);
            glEnd();
            break;
        case L2_SWITCH:
            drawBox(x - 18, y - 10, 36, 20, 0.25f, 0.65f, 0.78f);
            break;
        case AP:
            drawBox(x - 14, y - 8, 28, 16, 0.3f, 0.7f, 0.8f);
            glColor3f(0.1f, 0.1f, 0.1f);
            glBegin(GL_LINES);
            glVertex2f(x - 6, y + 8); glVertex2f(x - 10, y + 18);
            glVertex2f(x + 6, y + 8); glVertex2f(x + 10, y + 18);
            glEnd();
            break;
        case PC:
            drawBox(x - 12, y - 8, 24, 18, 0.4f, 0.75f, 0.9f);
            drawBox(x - 15, y - 13, 30, 5, 0.3f, 0.5f, 0.6f);
            break;
        case PRINTER:
            drawBox(x - 12, y - 8, 24, 14, 0.35f, 0.6f, 0.7f);
            drawBox(x - 8, y + 6, 16, 6, 0.95f, 0.95f, 0.95f);
            break;
        case LAPTOP:
            drawBox(x - 12, y - 5, 24, 15, 0.45f, 0.75f, 0.85f);
            drawBox(x - 16, y - 9, 32, 4, 0.3f, 0.5f, 0.6f);
            break;
        case PHONE:
            drawBox(x - 7, y - 11, 14, 22, 0.35f, 0.65f, 0.8f);
            break;
        case SERVER:
            drawBox(x - 11, y - 16, 22, 32, 0.3f, 0.55f, 0.75f);
            break;
    }

    drawText(x - 22, y - 23, n.name, GLUT_BITMAP_HELVETICA_10, 0.05f, 0.05f, 0.05f);
    if (!n.subtext.empty()) {
        if (n.subtext.find("192.168.100.6") != std::string::npos || n.subtext.find("192.168.101.199") != std::string::npos) {
            drawBox(x - 32, y + 16, 85, 16, 1.0f, 0.65f, 0.2f);
            drawText(x - 28, y + 20, n.subtext, GLUT_BITMAP_HELVETICA_10, 0.0f, 0.0f, 0.0f);
        } else {
            drawText(x - 22, y - 34, n.subtext, GLUT_BITMAP_HELVETICA_10, 0.25f, 0.25f, 0.25f);
        }
    }
}

void display() {
    glClearColor(0.98f, 0.98f, 0.98f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    // Top Enterprise Banner
    drawBox(510, 745, 210, 42, 0.45f, 0.73f, 0.98f);
    drawText(545, 762, "Enterprise-LAN-30429394", GLUT_BITMAP_HELVETICA_12, 0, 0, 0);

    // Left Container: Office Building
    drawBox(25, 165, 485, 570, 0.96f, 0.96f, 0.96f, 0.5f, true);
    drawBox(335, 690, 110, 40, 1.0f, 0.92f, 0.88f);
    drawText(340, 718, "Office Building (3 Floors)");
    drawText(340, 706, "45 Computers, 6 Printers");

    // Office VLAN Containers
    std::string offVlans[4] = {"VLAN 10: 192.168.100.0/26", "VLAN 20: 192.168.100.64/26", "VLAN 30: 192.168.100.128/26", "VLAN 40: 192.168.100.192/26"};
    float offY[4] = {605, 465, 335, 195};
    for (int i = 0; i < 4; i++) {
        drawBox(45, offY[i], 255, 115, 0.93f, 0.95f, 0.97f, 0.7f);
        drawText(195, offY[i] + 95, offVlans[i]);
    }

    // Right Container: Administration Building
    drawBox(715, 165, 650, 570, 0.97f, 0.97f, 0.97f, 0.4f, false);
    drawBox(820, 685, 130, 42, 1.0f, 0.85f, 0.7f);
    drawText(825, 713, "Administration Building (1 Floor)");
    drawText(825, 700, "15 Computers, 4 Printers");

    // Admin Coloured VLAN Boxes
    float admY[4] = {600, 460, 320, 180};
    float colors[4][3] = {{0.82f, 0.98f, 0.82f}, {0.93f, 0.82f, 0.96f}, {0.99f, 0.98f, 0.82f}, {0.82f, 0.96f, 0.99f}};
    std::string admVlans[4] = {"VLAN 80: 192.168.101.128/27", "VLAN 90: 192.168.101.160/27", "VLAN 100: 192.168.101.192/27", "VLAN 110: 192.168.101.224/27"};
    for (int i = 0; i < 4; i++) {
        drawBox(975, admY[i], 370, 120, colors[i][0], colors[i][1], colors[i][2], 0.85f);
        drawText(985, admY[i] + 100, admVlans[i]);
    }

    // OSPF & ISP Cloud Regions
    drawEllipse(455, 455, 50, 130, 0.98f, 0.93f, 0.95f, 0.6f);
    drawText(415, 455, "Single-Area OSPF Area 10");

    drawEllipse(775, 455, 50, 130, 0.96f, 0.88f, 0.94f, 0.6f);
    drawText(755, 455, "Single-Area OSPF Area 10");

    drawEllipse(615, 510, 100, 50, 0.98f, 0.92f, 0.95f, 0.6f);
    drawText(575, 515, "Single-Area OSPF Area 10");
    drawText(575, 495, "192.168.102.88/30");

    drawEllipse(560, 625, 42, 26, 0.96f, 0.92f, 0.94f, 0.8f);
    drawEllipse(665, 625, 42, 26, 0.96f, 0.92f, 0.94f, 0.8f);

    // IPSec VPN Yellow Zone
    drawEllipse(615, 445, 95, 22, 1.0f, 0.98f, 0.65f, 0.85f);
    drawText(545, 448, "IPSEC VPN, site-to-site VPN Tunnel");
    drawText(545, 435, "ACL Rule- 110 Extended");

    // Server-Side Network Box (VLAN 70)
    drawBox(525, 175, 165, 185, 0.83f, 0.85f, 0.98f, 0.85f);
    drawText(565, 190, "VLAN 70: 192.168.102.64/28");
    drawBox(555, 135, 110, 28, 0.85f, 0.98f, 0.85f);
    drawText(562, 145, "SERVER-SIDE NETWORK");

    // Draw Links
    for (const auto& l : links) {
        const Node& u = nodes[findNodeIdx(l.u)];
        const Node& v = nodes[findNodeIdx(l.v)];

        if (l.type == SERIAL_WAN) {
            glColor3f(0.9f, 0.1f, 0.1f);
            glLineWidth(2.0f);
            glBegin(GL_LINES);
            glVertex2f(u.x, u.y);
            glVertex2f(v.x, v.y);
            glEnd();
        } else if (l.type == ETH_CROSS || l.type == WIRELESS) {
            glEnable(GL_LINE_STIPPLE);
            glLineStipple(l.type == WIRELESS ? 1 : 3, 0xAAAA);
            glColor3f(0.15f, 0.15f, 0.15f);
            glLineWidth(1.3f);
            glBegin(GL_LINES);
            glVertex2f(u.x, u.y);
            glVertex2f(v.x, v.y);
            glEnd();
            glDisable(GL_LINE_STIPPLE);
        } else if (l.type == VPN_TUNNEL) {
            // Subtle cyan highlight for logical tunnel
            glEnable(GL_LINE_STIPPLE);
            glLineStipple(2, 0xFF00);
            glColor3f(0.8f, 0.6f, 0.0f);
            glLineWidth(2.5f);
            glBegin(GL_LINES);
            glVertex2f(u.x, u.y - 8);
            glVertex2f(v.x, v.y - 8);
            glEnd();
            glDisable(GL_LINE_STIPPLE);
        } else {
            glColor3f(0.1f, 0.1f, 0.1f);
            glLineWidth(1.5f);
            glBegin(GL_LINES);
            glVertex2f(u.x, u.y);
            glVertex2f(v.x, v.y);
            glEnd();
        }

        // Green Cisco link status triangles near endpoints
        if (l.type != WIRELESS && l.type != VPN_TUNNEL) {
            float dx = v.x - u.x, dy = v.y - u.y;
            float len = sqrtf(dx * dx + dy * dy);
            if (len > 0) {
                dx /= len; dy /= len;
                glColor3f(0.1f, 0.8f, 0.1f);
                glPointSize(5.0f);
                glBegin(GL_POINTS);
                glVertex2f(u.x + dx * 22, u.y + dy * 22);
                glVertex2f(v.x - dx * 22, v.y - dy * 22);
                glEnd();
            }
        }
    }

    // Draw Nodes
    for (const auto& n : nodes) {
        drawNodeIcon(n);
    }

    // Draw Active Animated Packets (PDUs)
    for (const auto& p : packets) {
        if (!p.active) continue;
        const Node& u = nodes[findNodeIdx(p.path[p.currentHop])];
        const Node& v = nodes[findNodeIdx(p.path[p.currentHop + 1])];
        float px = u.x + (v.x - u.x) * p.progress;
        float py = u.y + (v.y - u.y) * p.progress;

        // Envelope icon for PDU
        drawBox(px - 11, py - 7, 22, 14, p.r, p.g, p.b);
        glColor3f(1.0f, 1.0f, 1.0f);
        glBegin(GL_LINE_STRIP);
        glVertex2f(px - 11, py + 7);
        glVertex2f(px, py - 1);
        glVertex2f(px + 11, py + 7);
        glEnd();
        drawText(px - 25, py + 11, p.label, GLUT_BITMAP_HELVETICA_10, 0.0f, 0.2f, 0.0f);
    }

    // Bottom Cisco Packet Tracer PDU List Status Bar
    drawBox(0, 0, WIN_W, 95, 0.15f, 0.22f, 0.32f);
    drawBox(680, 8, 900, 78, 0.98f, 0.98f, 0.98f);
    drawText(20, 62, "CISCO PACKET TRACER - REALTIME OPENGL SIMULATION", GLUT_BITMAP_HELVETICA_12, 1.0f, 1.0f, 1.0f);
    drawText(20, 40, "Controls: [1] Send ICMP (PC 1 -> Laptop7)   [2] Send IPSec VPN Packet   [3] Send HTTP Server Request   [SPACE] Toggle Auto-Traffic", GLUT_BITMAP_HELVETICA_12, 0.7f, 0.9f, 1.0f);
    drawText(20, 18, std::string("Auto-Traffic: ") + (autoTraffic ? "ON" : "OFF") + " | Active PDUs in flight: " + std::to_string(packets.size()), GLUT_BITMAP_HELVETICA_12, 0.9f, 0.9f, 0.2f);

    // PDU Window Table Text (matching screenshot)
    drawText(700, 66, "Last Status    Source      Destination    Type     Color     Time(sec)    Periodic", GLUT_BITMAP_HELVETICA_12, 0.1f, 0.1f, 0.1f);
    drawText(700, 42, "Successful     PC 1        Laptop7        ICMP               0.000        N", GLUT_BITMAP_HELVETICA_12, 0.0f, 0.4f, 0.0f);
    drawBox(956, 40, 12, 12, 0.1f, 0.85f, 0.2f); // Green ICMP square

    glutSwapBuffers();
}

void update(int value) {
    // Advance all active packets
    for (size_t i = 0; i < packets.size(); i++) {
        if (!packets[i].active) continue;
        packets[i].progress += packets[i].speed;
        if (packets[i].progress >= 1.0f) {
            packets[i].progress = 0.0f;
            packets[i].currentHop++;
            if (packets[i].currentHop >= (int)packets[i].path.size() - 1) {
                // If it was an ICMP Echo Request reaching Laptop7, spawn the Echo Reply back to PC 1
                if (packets[i].label == "ICMP Echo Req (PC1->Laptop7)") {
                    spawnPacket({48, 20, 16, 6, 1, 2, 0, 4, 10, 22}, "ICMP Echo Reply (Laptop7->PC1)", 0.0f, 0.75f, 0.4f, 0.018f);
                }
                packets[i].active = false;
            }
        }
    }

    // Remove finished packets
    for (int i = (int)packets.size() - 1; i >= 0; i--) {
        if (!packets[i].active) packets.erase(packets.begin() + i);
    }

    // Periodic random traffic if enabled
    static int tick = 0;
    tick++;
    if (autoTraffic && tick % 95 == 0) {
        int r = rand() % 3;
        if (r == 0) triggerICMPScenario();
        else if (r == 1) triggerVPNScenario();
        else triggerServerScenario();
    }

    glutPostRedisplay();
    glutTimerFunc(16, update, 0); // ~60 FPS
}

void keyboard(unsigned char key, int x, int y) {
    if (key == '1') triggerICMPScenario();
    else if (key == '2') triggerVPNScenario();
    else if (key == '3') triggerServerScenario();
    else if (key == ' ') autoTraffic = !autoTraffic;
    else if (key == 27) exit(0);
}

void reshape(int w, int h) {
    glViewport(0, 0, w, h);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluOrtho2D(0, WIN_W, 0, WIN_H);
    glMatrixMode(GL_MODELVIEW);
}

int main(int argc, char** argv) {
    srand((unsigned int)time(0));
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB);
    glutInitWindowSize(WIN_W, WIN_H);
    glutCreateWindow("Cisco Packet Tracer - Enterprise-LAN-30429394 OpenGL Live Simulation");

    initTopology();
    triggerICMPScenario(); // Start immediately with the PC 1 -> Laptop7 ICMP packet

    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(keyboard);
    glutTimerFunc(16, update, 0);

    glutMainLoop();
    return 0;
}