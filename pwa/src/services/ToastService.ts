/**
 * Toast notifications, using the DaisyUI toast component
 */

import { html, render } from 'lit';
import {
  checkCircleIcon,
  exclamationTriangleIcon,
  informationCircleIcon,
  xCircleIcon
} from '../utils/icons';

export type ToastType = 'info' | 'success' | 'warning' | 'error';

const ICONS = {
  info: informationCircleIcon,
  success: checkCircleIcon,
  warning: exclamationTriangleIcon,
  error: xCircleIcon
};

const FADE_MS = 300;

class ToastService {
  private container = document.createElement('div');

  constructor() {
    this.container.className = 'toast toast-center toast-middle z-1000';
    document.body.appendChild(this.container);
  }

  show(message: string, type: ToastType = 'info', duration = 3000) {
    const alert = document.createElement('div');
    alert.className = `alert alert-${type}`;
    render(html`${ICONS[type]('shrink-0 w-6 h-6')}<span>${message}</span>`, alert);
    this.container.appendChild(alert);

    setTimeout(() => {
      alert.classList.add('opacity-0', 'transition-opacity', 'duration-300');
      setTimeout(() => alert.remove(), FADE_MS);
    }, duration);
  }
}

export const toastService = new ToastService();
