export function generateICS(event: CalendarEvent): string {
  const formatDate = (date: Date): string => {
    return date.toISOString().replace(/[-:]/g, '').split('.')[0] + 'Z';
  };

  const escapeText = (text: string): string => {
    return text.replace(/[,;\\]/g, '\\$&').replace(/\n/g, '\\n');
  };

  const lines = [
    'BEGIN:VCALENDAR',
    'VERSION:2.0',
    'PRODID:-//RAJA Mind Map//EN',
    'CALSCALE:GREGORIAN',
    'METHOD:PUBLISH',
    'BEGIN:VEVENT',
    `UID:${crypto.randomUUID()}@raja.mindmap`,
    `DTSTAMP:${formatDate(new Date())}`,
    `DTSTART:${formatDate(event.start)}`,
    `DTEND:${formatDate(event.end)}`,
    `SUMMARY:${escapeText(event.summary)}`,
    `DESCRIPTION:${escapeText(event.description)}`,
  ];

  if (event.location) {
    lines.push(`LOCATION:${escapeText(event.location)}`);
  }

  if (event.url) {
    lines.push(`URL:${event.url}`);
  }

  for (const reminder of event.reminders) {
    lines.push(`BEGIN:VALARM`);
    lines.push(`ACTION:DISPLAY`);
    lines.push(`DESCRIPTION:Reminder`);
    lines.push(`TRIGGER:-PT${reminder}M`);
    lines.push(`END:VALARM`);
  }

  lines.push('END:VEVENT');
  lines.push('END:VCALENDAR');

  return lines.join('\r\n');
}

export function downloadICS(event: CalendarEvent, filename: string = 'raja-event.ics'): void {
  const icsContent = generateICS(event);
  const blob = new Blob([icsContent], { type: 'text/calendar;charset=utf-8' });
  const url = URL.createObjectURL(blob);
  const link = document.createElement('a');
  link.href = url;
  link.download = filename;
  document.body.appendChild(link);
  link.click();
  document.body.removeChild(link);
  URL.revokeObjectURL(url);
}

export function createCalendarEventFromNode(node: MindNode, path: MindNode[]): CalendarEvent {
  const pathText = path.map((n) => n.text).join(' → ');
  const childrenText = node.children.length > 0
    ? '\n\nSub-ideas:\n' + node.children.map((c) => `• ${c.text}`).join('\n')
    : '';

  return {
    summary: node.text,
    description: `Path: ${pathText}${childrenText}\n\nCreated from RAJA Mind Map`,
    start: new Date(Date.now() + 24 * 60 * 60 * 1000), // Tomorrow
    end: new Date(Date.now() + 25 * 60 * 60 * 1000), // Tomorrow + 1 hour
    reminders: [60, 1440], // 1 hour before, 1 day before
    url: window.location.href,
  };
}