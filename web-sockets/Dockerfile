# Shared image for Node examples. Starts examples/$EXAMPLE/<server|client>.js
# Examples that need something else ship their own examples/<name>/Dockerfile.
FROM node:22-alpine
ARG EXAMPLE
ENV EXAMPLE=$EXAMPLE
WORKDIR /app
COPY package.json ./
RUN npm install --omit=dev
COPY examples ./examples
ENTRYPOINT ["sh", "-c", "exec node examples/$EXAMPLE/$0.js"]
